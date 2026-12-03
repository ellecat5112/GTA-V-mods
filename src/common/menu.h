// In-game trainer menu: a tree of Menus drawn with game natives, driven by the keyboard.
#pragma once
#include "util.h"
#include <functional>
#include <memory>

struct Menu;

struct MenuItem
{
    enum Kind { Action, Toggle, Int, Float, List, Text, Sub };
    Kind kind = Action;
    std::string label, help;
    std::function<void()> callback; // Action: run on select. Others: run after the value changes.
    bool* b = nullptr;
    int* i = nullptr;
    float* f = nullptr;
    std::string* s = nullptr;
    float min = 0, max = 0, step = 1;
    int maxLen = 0;
    std::vector<std::string> options;
    Menu* sub = nullptr;
};

struct Menu
{
    std::string title;
    std::vector<MenuItem> items;
    std::vector<std::unique_ptr<Menu>> children;
    int selected = 0, scroll = 0;

    explicit Menu(const std::string& t) : title(t) {}

    void action(const std::string& label, std::function<void()> fn, const std::string& help = "")
    {
        MenuItem it; it.kind = MenuItem::Action; it.label = label; it.callback = fn; it.help = help;
        items.push_back(it);
    }

    void toggle(const std::string& label, bool* value, std::function<void()> onChange = {}, const std::string& help = "")
    {
        MenuItem it; it.kind = MenuItem::Toggle; it.label = label; it.b = value; it.callback = onChange; it.help = help;
        items.push_back(it);
    }

    void number(const std::string& label, int* value, int min, int max, int step,
                std::function<void()> onChange = {}, const std::string& help = "")
    {
        MenuItem it; it.kind = MenuItem::Int; it.label = label; it.i = value;
        it.min = (float)min; it.max = (float)max; it.step = (float)step; it.callback = onChange; it.help = help;
        items.push_back(it);
    }

    void number(const std::string& label, float* value, float min, float max, float step,
                std::function<void()> onChange = {}, const std::string& help = "")
    {
        MenuItem it; it.kind = MenuItem::Float; it.label = label; it.f = value;
        it.min = min; it.max = max; it.step = step; it.callback = onChange; it.help = help;
        items.push_back(it);
    }

    void list(const std::string& label, int* index, const std::vector<std::string>& options,
              std::function<void()> onChange = {}, const std::string& help = "")
    {
        MenuItem it; it.kind = MenuItem::List; it.label = label; it.i = index; it.options = options;
        it.callback = onChange; it.help = help;
        items.push_back(it);
    }

    void text(const std::string& label, std::string* value, int maxLen,
              std::function<void()> onChange = {}, const std::string& help = "")
    {
        MenuItem it; it.kind = MenuItem::Text; it.label = label; it.s = value; it.maxLen = maxLen;
        it.callback = onChange; it.help = help;
        items.push_back(it);
    }

    Menu& submenu(const std::string& label, const std::string& help = "")
    {
        children.push_back(std::unique_ptr<Menu>(new Menu(label)));
        MenuItem it; it.kind = MenuItem::Sub; it.label = label; it.sub = children.back().get(); it.help = help;
        items.push_back(it);
        return *children.back();
    }
};

class MenuController
{
public:
    std::function<void()> onClose;
    int openKey = VK_F6;

    explicit MenuController(Menu* root) : root_(root) {}

    bool isOpen() const { return !stack_.empty(); }

    void open()
    {
        stack_.assign(1, root_);
        sound("SELECT");
    }

    void close()
    {
        stack_.clear();
        sound("BACK");
        if (onClose) onClose();
    }

    void tick()
    {
        if (keyJustPressed(openKey)) { if (isOpen()) close(); else open(); }

        if (!isOpen())
        {
            // Throw away navigation presses made while the menu was closed.
            const int nav[] = { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_BACK,
                                VK_NUMPAD8, VK_NUMPAD2, VK_NUMPAD4, VK_NUMPAD6, VK_NUMPAD5, VK_NUMPAD0 };
            for (int k : nav) keyJustPressed(k);
            return;
        }

        disableGameControls();
        handleInput();
        if (isOpen()) draw();
    }

private:
    Menu* root_;
    std::vector<Menu*> stack_;
    int repeatKey_ = 0;
    DWORD repeatAt_ = 0;

    static const int MAX_VISIBLE = 12;

    static void sound(const char* name)
    {
        PLAY_SOUND_FRONTEND(-1, name, "HUD_FRONTEND_DEFAULT_SOUNDSET", TRUE);
    }

    // True on the first press. With repeat, also true repeatedly while held (scrolling, values).
    // Select/back never repeat, so one press can't trigger an action twice.
    bool nav(int vk1, int vk2, bool repeat = true)
    {
        DWORD now = GetTickCount();
        for (int vk : { vk1, vk2 })
        {
            if (keyJustPressed(vk))
            {
                repeatKey_ = repeat ? vk : 0;
                repeatAt_ = now + 400;
                return true;
            }
            if (repeat && vk == repeatKey_ && keyHeld(vk) && now >= repeatAt_) { repeatAt_ = now + 70; return true; }
        }
        return false;
    }

    static void disableGameControls()
    {
        // phone, weapon wheel, radio wheel, character wheel, melee, cellphone navigation
        const int controls[] = { 27, 37, 85, 19, 140, 141, 142, 263, 264, 172, 173, 174, 175, 176, 177, 178, 199, 200, 202 };
        for (int c : controls) DISABLE_CONTROL_ACTION(0, c, TRUE);
    }

    void handleInput()
    {
        Menu* m = stack_.back();
        int count = (int)m->items.size();

        if (nav(VK_BACK, VK_NUMPAD0, false))
        {
            stack_.pop_back();
            if (stack_.empty()) { stack_.push_back(m); close(); }
            else sound("BACK");
            return;
        }
        if (count == 0) return;

        if (nav(VK_UP, VK_NUMPAD8))   { m->selected = (m->selected - 1 + count) % count; sound("NAV_UP_DOWN"); }
        if (nav(VK_DOWN, VK_NUMPAD2)) { m->selected = (m->selected + 1) % count; sound("NAV_UP_DOWN"); }

        MenuItem& it = m->items[m->selected];
        int dir = 0;
        if (nav(VK_LEFT, VK_NUMPAD4)) dir = -1;
        if (nav(VK_RIGHT, VK_NUMPAD6)) dir = 1;
        bool accept = nav(VK_RETURN, VK_NUMPAD5, false);

        switch (it.kind)
        {
        case MenuItem::Action:
            if (accept) { sound("SELECT"); if (it.callback) it.callback(); }
            break;
        case MenuItem::Toggle:
            if (accept || dir) { *it.b = !*it.b; sound("SELECT"); if (it.callback) it.callback(); }
            break;
        case MenuItem::Int:
            if (dir)
            {
                int v = *it.i + dir * (int)it.step;
                if (v < (int)it.min) v = (int)it.max;
                if (v > (int)it.max) v = (int)it.min;
                *it.i = v;
                sound("NAV_LEFT_RIGHT");
                if (it.callback) it.callback();
            }
            break;
        case MenuItem::Float:
            if (dir)
            {
                float v = *it.f + dir * it.step;
                if (v < it.min - 1e-4f) v = it.min;
                if (v > it.max + 1e-4f) v = it.max;
                *it.f = std::round(v / it.step) * it.step;
                sound("NAV_LEFT_RIGHT");
                if (it.callback) it.callback();
            }
            break;
        case MenuItem::List:
            if ((dir || accept) && !it.options.empty())
            {
                int n = (int)it.options.size();
                *it.i = ((*it.i + (dir ? dir : 1)) % n + n) % n;
                sound("NAV_LEFT_RIGHT");
                if (it.callback) it.callback();
            }
            break;
        case MenuItem::Text:
            if (accept)
            {
                std::string v = *it.s;
                if (keyboardInput(v, it.maxLen)) { *it.s = v; if (it.callback) it.callback(); }
            }
            break;
        case MenuItem::Sub:
            if (accept || dir == 1) { stack_.push_back(it.sub); sound("SELECT"); }
            break;
        }
    }

    static void text(const std::string& s, float x, float y, float scale, int r, int g, int b, int a,
                     int justify, float wrapL, float wrapR, int font = 0)
    {
        SET_TEXT_FONT(font);
        SET_TEXT_SCALE(0.0f, scale);
        SET_TEXT_COLOUR(r, g, b, a);
        SET_TEXT_JUSTIFICATION(justify); // 0 centre, 1 left, 2 right
        SET_TEXT_WRAP(wrapL, wrapR);
        BEGIN_TEXT_COMMAND_DISPLAY_TEXT("STRING");
        ADD_TEXT_COMPONENT_SUBSTRING_PLAYER_NAME(s.substr(0, 99).c_str());
        END_TEXT_COMMAND_DISPLAY_TEXT(x, y, 0);
    }

    static std::string valueText(const MenuItem& it, bool selected)
    {
        char buf[64];
        std::string v;
        switch (it.kind)
        {
        case MenuItem::Toggle: return *it.b ? "~g~ON" : "~r~OFF";
        case MenuItem::Int:    v = std::to_string(*it.i); break;
        case MenuItem::Float:  std::snprintf(buf, sizeof(buf), it.step < 0.1f ? "%.2f" : "%.1f", *it.f); v = buf; break;
        case MenuItem::List:   v = it.options.empty() ? "-" : it.options[(size_t)*it.i % it.options.size()]; break;
        case MenuItem::Text:   return it.s->empty() ? "(empty)" : *it.s;
        case MenuItem::Sub:    return ">>";
        default:               return "";
        }
        return selected ? "< " + v + " >" : v;
    }

    void draw()
    {
        Menu* m = stack_.back();
        const float x0 = 0.735f, w = 0.25f, cx = x0 + w / 2;
        const float headerH = 0.075f, subH = 0.032f, itemH = 0.034f;
        float y = 0.07f;

        // Header
        DRAW_RECT(cx, y + headerH / 2, w, headerH, 214, 51, 132, 230, FALSE);
        text("Silly Trainer", cx, y + 0.012f, 0.85f, 255, 255, 255, 255, 0, 0.0f, 1.0f, 1);
        y += headerH;

        // Sub-header: current menu + position
        int count = (int)m->items.size();
        DRAW_RECT(cx, y + subH / 2, w, subH, 10, 10, 10, 235, FALSE);
        text(upper(m->title), x0 + 0.006f, y + 0.005f, 0.32f, 214, 51, 132, 255, 1, x0, x0 + w);
        text(std::to_string(count ? m->selected + 1 : 0) + " / " + std::to_string(count),
             0, y + 0.005f, 0.32f, 255, 255, 255, 255, 2, x0, x0 + w - 0.006f);
        y += subH;

        // Items (scrolling window)
        if (m->selected < m->scroll) m->scroll = m->selected;
        if (m->selected >= m->scroll + MAX_VISIBLE) m->scroll = m->selected - MAX_VISIBLE + 1;
        for (int idx = m->scroll; idx < count && idx < m->scroll + MAX_VISIBLE; ++idx)
        {
            const MenuItem& it = m->items[idx];
            bool sel = idx == m->selected;
            if (sel) DRAW_RECT(cx, y + itemH / 2, w, itemH, 240, 240, 240, 245, FALSE);
            else     DRAW_RECT(cx, y + itemH / 2, w, itemH, 0, 0, 0, 180, FALSE);
            int c = sel ? 10 : 245;
            text(it.label, x0 + 0.006f, y + 0.006f, 0.34f, c, c, c, 255, 1, x0, x0 + w);
            std::string v = valueText(it, sel);
            if (!v.empty()) text(v, 0, y + 0.006f, 0.34f, c, c, c, 255, 2, x0, x0 + w - 0.006f);
            y += itemH;
        }

        // Help line for the selected item, then key hints
        std::string help = count ? m->items[m->selected].help : "";
        if (!help.empty())
        {
            DRAW_RECT(cx, y + 0.003f + 0.022f, w, 0.044f, 0, 0, 0, 200, FALSE);
            text(help, x0 + 0.006f, y + 0.008f, 0.29f, 230, 230, 230, 255, 1, x0 + 0.006f, x0 + w - 0.006f);
            y += 0.05f;
        }
        DRAW_RECT(cx, y + 0.003f + 0.013f, w, 0.026f, 214, 51, 132, 200, FALSE);
        text("Arrows/NumPad: move   Enter: select   Backspace: back", cx, y + 0.005f, 0.26f,
             255, 255, 255, 255, 0, 0.0f, 1.0f);
    }
};
