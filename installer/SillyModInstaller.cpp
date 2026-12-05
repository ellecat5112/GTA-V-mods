// SillyModInstaller.exe - finds GTA V (Enhanced or Legacy) through Steam and installs story-mode
// script mods for you: Script Hook V, .asi plugins, ScriptHookVDotNet scripts and their files.
//
// How it decides where things go (see planSource):
//   * A folder holding an .asi, ScriptHookV.dll, dinput8.dll or ScriptHookVDotNet*.dll is an
//     "anchor": it maps onto the game folder, and everything inside it is copied relative to it.
//   * A folder called "scripts" maps onto <game>\scripts.
//   * Loose .cs/.vb files and .NET .dlls that reference ScriptHookVDotNet go into <game>\scripts.
//   * If two parts of a download would install the same file (e.g. "Enhanced" and "Legacy"
//     versions, or "Option A"/"Option B"), each part is scored on its folder name against your
//     game edition and the best one is used. A tie is asked about.
//   * Game-file replacements (.rpf, .ytd, .oiv...) need OpenIV and are listed, never installed.
// Every overwritten file is backed up, every install is recorded, and any mod can be undone.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace fs = std::filesystem;

// ---------------------------------------------------------------------------------------------
// Text helpers
// ---------------------------------------------------------------------------------------------
static std::string toUtf8(const std::wstring& w)
{
    if (w.empty()) return {};
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), (int)w.size(), &s[0], n, nullptr, nullptr);
    return s;
}

static std::wstring toWide(const std::string& s, UINT cp = CP_UTF8)
{
    if (s.empty()) return {};
    int n = MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(cp, 0, s.data(), (int)s.size(), &w[0], n);
    return w;
}

static std::string u8(const fs::path& p) { return toUtf8(p.wstring()); }
static fs::path P(const std::string& s) { return fs::path(toWide(s)); }

static std::string lower(std::string s)
{
    for (char& c : s)
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    return s;
}

static bool startsWith(const std::string& s, const std::string& p) { return s.compare(0, p.size(), p) == 0; }
static bool contains(const std::string& s, const std::string& p) { return s.find(p) != std::string::npos; }

static std::string trim(std::string s)
{
    while (!s.empty() && (s.back() == '\r' || s.back() == '\n' || s.back() == ' ' || s.back() == '\t')) s.pop_back();
    size_t i = 0;
    while (i < s.size() && (s[i] == ' ' || s[i] == '\t')) i++;
    return s.substr(i);
}

// Paths as stored in the records: backslashes, compared case-insensitively.
static std::string relKey(const fs::path& rel)
{
    std::string s = u8(rel);
    std::replace(s.begin(), s.end(), '/', '\\');
    return s;
}

// ---------------------------------------------------------------------------------------------
// Console
// ---------------------------------------------------------------------------------------------
static HANDLE g_in, g_out;
static bool g_conIn = false, g_conOut = false, g_eof = false;

static void say(const std::string& s)
{
    if (g_conOut)
    {
        std::wstring w = toWide(s);
        DWORD n = 0;
        WriteConsoleW(g_out, w.data(), (DWORD)w.size(), &n, nullptr);
    }
    else
    {
        fwrite(s.data(), 1, s.size(), stdout);
        fflush(stdout);
    }
}
static void line(const std::string& s = "") { say(s + "\n"); }
static void color(WORD a)
{
    if (g_conOut) SetConsoleTextAttribute(g_out, a);
}
static void good(const std::string& s) { color(10); line("  [OK] " + s); color(7); }
static void warn(const std::string& s) { color(14); line("  [!]  " + s); color(7); }
static void bad(const std::string& s) { color(12); line("  [X]  " + s); color(7); }
static void title(const std::string& s) { color(11); line(s); color(7); }

static std::string ask(const std::string& prompt)
{
    say(prompt);
    std::string r;
    if (g_eof) { line(); return r; }
    if (g_conIn)
    {
        std::vector<wchar_t> buf(4096);
        DWORD n = 0;
        if (!ReadConsoleW(g_in, buf.data(), (DWORD)buf.size() - 1, &n, nullptr) || n == 0) { g_eof = true; line(); return r; }
        r = toUtf8(std::wstring(buf.data(), n));
    }
    else
    {
        char buf[4096];
        if (!fgets(buf, sizeof buf, stdin)) { g_eof = true; line(); return r; }
        r = buf;
        line(trim(r));  // echo, so a log of a piped session reads naturally
    }
    return trim(r);
}

static bool askYes(const std::string& prompt, bool def = true)
{
    for (;;)
    {
        std::string a = lower(ask(prompt + (def ? " [Y/n] " : " [y/N] ")));
        if (a.empty()) return def;
        if (a[0] == 'y') return true;
        if (a[0] == 'n') return false;
    }
}

// A path typed or dragged into the console may come wrapped in quotes.
static std::string unquote(std::string s)
{
    s = trim(s);
    if (s.size() >= 2 && s.front() == '"' && s.back() == '"') s = s.substr(1, s.size() - 2);
    return s;
}

static void pause()
{
    if (!g_eof) ask("\nPress Enter to continue...");
}

// ---------------------------------------------------------------------------------------------
// CRC32 + inflate (a small "puff"-style decoder), so .zip files open without other programs
// ---------------------------------------------------------------------------------------------
static uint32_t crc32(const std::vector<uint8_t>& d)
{
    static uint32_t table[256];
    static bool made = false;
    if (!made)
    {
        for (uint32_t i = 0; i < 256; i++)
        {
            uint32_t c = i;
            for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
            table[i] = c;
        }
        made = true;
    }
    uint32_t c = 0xFFFFFFFFu;
    for (uint8_t b : d) c = table[(c ^ b) & 0xFF] ^ (c >> 8);
    return c ^ 0xFFFFFFFFu;
}

namespace inflate_impl
{
struct Fail {};
struct State
{
    const uint8_t* in;
    size_t inLen, inPos = 0;
    uint32_t bitBuf = 0;
    int bitCnt = 0;
    std::vector<uint8_t>* out;
};
struct Huff
{
    short count[16];
    short symbol[288];
};

static int bits(State& s, int need)
{
    uint32_t val = s.bitBuf;
    while (s.bitCnt < need)
    {
        if (s.inPos == s.inLen) throw Fail();
        val |= (uint32_t)s.in[s.inPos++] << s.bitCnt;
        s.bitCnt += 8;
    }
    s.bitBuf = val >> need;
    s.bitCnt -= need;
    return (int)(val & ((1u << need) - 1));
}

static int decode(State& s, const Huff& h)
{
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++)
    {
        code |= bits(s, 1);
        int count = h.count[len];
        if (code - count < first) return h.symbol[index + (code - first)];
        index += count;
        first += count;
        first <<= 1;
        code <<= 1;
    }
    return -1;
}

static int construct(Huff& h, const short* length, int n)
{
    short offs[16];
    for (int len = 0; len < 16; len++) h.count[len] = 0;
    for (int sym = 0; sym < n; sym++) h.count[length[sym]]++;
    if (h.count[0] == n) return 0;
    int left = 1;
    for (int len = 1; len < 16; len++)
    {
        left <<= 1;
        left -= h.count[len];
        if (left < 0) return left;
    }
    offs[1] = 0;
    for (int len = 1; len < 15; len++) offs[len + 1] = (short)(offs[len] + h.count[len]);
    for (int sym = 0; sym < n; sym++)
        if (length[sym] != 0) h.symbol[offs[length[sym]]++] = (short)sym;
    return left;
}

static void stored(State& s)
{
    s.bitBuf = 0;
    s.bitCnt = 0;
    if (s.inPos + 4 > s.inLen) throw Fail();
    unsigned len = s.in[s.inPos] | (s.in[s.inPos + 1] << 8);
    unsigned nlen = s.in[s.inPos + 2] | (s.in[s.inPos + 3] << 8);
    s.inPos += 4;
    if (len != (~nlen & 0xFFFF) || s.inPos + len > s.inLen) throw Fail();
    s.out->insert(s.out->end(), s.in + s.inPos, s.in + s.inPos + len);
    s.inPos += len;
}

static void codes(State& s, const Huff& lencode, const Huff& distcode)
{
    static const short lens[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                   35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
    static const short lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
    static const short dists[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                                    257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
    static const short dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
    std::vector<uint8_t>& out = *s.out;
    for (;;)
    {
        int symbol = decode(s, lencode);
        if (symbol < 0) throw Fail();
        if (symbol < 256) { out.push_back((uint8_t)symbol); continue; }
        if (symbol == 256) return;
        symbol -= 257;
        if (symbol >= 29) throw Fail();
        size_t len = lens[symbol] + bits(s, lext[symbol]);
        symbol = decode(s, distcode);
        if (symbol < 0 || symbol >= 30) throw Fail();
        size_t dist = dists[symbol] + bits(s, dext[symbol]);
        if (dist > out.size()) throw Fail();
        size_t from = out.size() - dist;
        for (size_t i = 0; i < len; i++) out.push_back(out[from + i]);
    }
}

static void fixed(State& s)
{
    static Huff lencode, distcode;
    static bool made = false;
    if (!made)
    {
        short lengths[288];
        int sym = 0;
        for (; sym < 144; sym++) lengths[sym] = 8;
        for (; sym < 256; sym++) lengths[sym] = 9;
        for (; sym < 280; sym++) lengths[sym] = 7;
        for (; sym < 288; sym++) lengths[sym] = 8;
        construct(lencode, lengths, 288);
        for (sym = 0; sym < 30; sym++) lengths[sym] = 5;
        construct(distcode, lengths, 30);
        made = true;
    }
    codes(s, lencode, distcode);
}

static void dynamic(State& s)
{
    static const short order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
    short lengths[320];
    Huff lencode, distcode;
    int nlen = bits(s, 5) + 257, ndist = bits(s, 5) + 1, ncode = bits(s, 4) + 4;
    if (nlen > 286 || ndist > 30) throw Fail();
    int index = 0;
    for (; index < ncode; index++) lengths[order[index]] = (short)bits(s, 3);
    for (; index < 19; index++) lengths[order[index]] = 0;
    if (construct(lencode, lengths, 19) != 0) throw Fail();
    index = 0;
    while (index < nlen + ndist)
    {
        int symbol = decode(s, lencode);
        if (symbol < 0) throw Fail();
        if (symbol < 16) { lengths[index++] = (short)symbol; continue; }
        short len = 0;
        if (symbol == 16)
        {
            if (index == 0) throw Fail();
            len = lengths[index - 1];
            symbol = 3 + bits(s, 2);
        }
        else if (symbol == 17) symbol = 3 + bits(s, 3);
        else symbol = 11 + bits(s, 7);
        if (index + symbol > nlen + ndist) throw Fail();
        while (symbol--) lengths[index++] = len;
    }
    if (lengths[256] == 0) throw Fail();
    int err = construct(lencode, lengths, nlen);
    if (err < 0 || (err > 0 && nlen - lencode.count[0] != 1)) throw Fail();
    err = construct(distcode, lengths + nlen, ndist);
    if (err < 0 || (err > 0 && ndist - distcode.count[0] != 1)) throw Fail();
    codes(s, lencode, distcode);
}
}  // namespace inflate_impl

static bool inflate(const std::vector<uint8_t>& in, std::vector<uint8_t>& out, size_t expected)
{
    using namespace inflate_impl;
    out.clear();
    out.reserve(expected);
    State s{in.data(), in.size(), 0, 0, 0, &out};
    try
    {
        int last;
        do
        {
            last = bits(s, 1);
            int type = bits(s, 2);
            if (type == 0) stored(s);
            else if (type == 1) fixed(s);
            else if (type == 2) dynamic(s);
            else return false;
        } while (!last);
    }
    catch (Fail&)
    {
        return false;
    }
    return true;
}

// ---------------------------------------------------------------------------------------------
// Files and archives
// ---------------------------------------------------------------------------------------------
static bool readFile(const fs::path& p, std::vector<uint8_t>& data)
{
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    data.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    return true;
}

static bool writeFile(const fs::path& p, const void* data, size_t size)
{
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write((const char*)data, (std::streamsize)size);
    return (bool)f;
}

// MinGW's fs::copy_file can't overwrite an existing file, so use Windows' own copy.
static void copyFile(const fs::path& from, const fs::path& to, std::error_code& ec)
{
    ec.clear();
    SetFileAttributesW(to.c_str(), FILE_ATTRIBUTE_NORMAL);  // in case it's read-only
    if (!CopyFileW(from.c_str(), to.c_str(), FALSE)) ec = std::error_code((int)GetLastError(), std::system_category());
}

static void copyTree(const fs::path& from, const fs::path& to, std::error_code& ec)
{
    ec.clear();
    std::error_code it_ec;
    for (auto it = fs::recursive_directory_iterator(from, it_ec); !it_ec && it != fs::recursive_directory_iterator(); it.increment(it_ec))
    {
        if (!it->is_regular_file(it_ec)) continue;
        fs::path dest = to / it->path().lexically_relative(from);
        fs::create_directories(dest.parent_path(), ec);
        copyFile(it->path(), dest, ec);
        if (ec) return;
    }
    if (it_ec) ec = it_ec;
}

static bool sameFile(const fs::path& a, const fs::path& b)
{
    std::error_code ec;
    auto sa = fs::file_size(a, ec);
    if (ec) return false;
    auto sb = fs::file_size(b, ec);
    if (ec || sa != sb) return false;
    if (sa > 512ull * 1024 * 1024) return false;
    std::vector<uint8_t> da, db;
    return readFile(a, da) && readFile(b, db) && da == db;
}

// Searches a file for an ASCII string (used to see what a .dll/.asi links against).
static bool fileMentions(const fs::path& p, const std::string& needle)
{
    std::error_code ec;
    if (fs::file_size(p, ec) > 64ull * 1024 * 1024 || ec) return false;
    std::vector<uint8_t> d;
    if (!readFile(p, d)) return false;
    return std::search(d.begin(), d.end(), needle.begin(), needle.end()) != d.end();
}

static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | ((uint32_t)p[3] << 24); }

// Joins an archive member name onto outDir, refusing "..", drive letters and absolute paths.
static bool safeRel(const std::wstring& name, fs::path& rel)
{
    rel.clear();
    size_t i = 0;
    while (i <= name.size())
    {
        size_t j = name.find_first_of(L"/\\", i);
        if (j == std::wstring::npos) j = name.size();
        std::wstring part = name.substr(i, j - i);
        i = j + 1;
        if (part.empty() || part == L".") continue;
        if (part == L".." || part.find(L':') != std::wstring::npos) return false;
        rel /= part;
    }
    return !rel.empty();
}

static bool extractZip(const fs::path& zip, const fs::path& outDir, std::string& err)
{
    std::ifstream f(zip, std::ios::binary);
    if (!f) { err = "can't open it"; return false; }
    f.seekg(0, std::ios::end);
    uint64_t size = (uint64_t)f.tellg();
    size_t tail = (size_t)std::min<uint64_t>(size, 65557);
    if (tail < 22) { err = "not a zip file"; return false; }
    std::vector<uint8_t> t(tail);
    f.seekg((std::streamoff)(size - tail));
    f.read((char*)t.data(), (std::streamsize)tail);
    long eocd = -1;
    for (long i = (long)tail - 22; i >= 0; i--)
        if (rd32(&t[i]) == 0x06054b50) { eocd = i; break; }
    if (eocd < 0) { err = "not a zip file"; return false; }
    uint16_t count = rd16(&t[eocd + 10]);
    uint32_t cdSize = rd32(&t[eocd + 12]), cdOff = rd32(&t[eocd + 16]);
    if (cdOff == 0xFFFFFFFFu || count == 0xFFFF || cdSize == 0xFFFFFFFFu) { err = "very large (zip64) archive"; return false; }
    std::vector<uint8_t> cd(cdSize);
    f.seekg(cdOff);
    f.read((char*)cd.data(), cdSize);
    if (!f) { err = "damaged zip"; return false; }
    size_t p = 0;
    for (unsigned n = 0; n < count; n++)
    {
        if (p + 46 > cd.size() || rd32(&cd[p]) != 0x02014b50) { err = "damaged zip"; return false; }
        uint16_t flags = rd16(&cd[p + 8]), method = rd16(&cd[p + 10]);
        uint32_t crc = rd32(&cd[p + 16]), csize = rd32(&cd[p + 20]), usize = rd32(&cd[p + 24]);
        uint16_t nlen = rd16(&cd[p + 28]), xlen = rd16(&cd[p + 30]), clen = rd16(&cd[p + 32]);
        uint32_t lho = rd32(&cd[p + 42]);
        if (p + 46 + nlen > cd.size()) { err = "damaged zip"; return false; }
        std::string raw((const char*)&cd[p + 46], nlen);
        p += 46 + nlen + xlen + clen;
        std::wstring name = toWide(raw, (flags & 0x800) ? CP_UTF8 : 437);
        if (name.empty() || name.back() == L'/' || name.back() == L'\\') continue;  // folder entry
        fs::path rel;
        if (!safeRel(name, rel)) continue;  // never write outside the work folder
        if (flags & 1) { err = "password-protected"; return false; }
        if (csize == 0xFFFFFFFFu || usize == 0xFFFFFFFFu) { err = "very large (zip64) archive"; return false; }

        uint8_t lh[30];
        f.seekg(lho);
        f.read((char*)lh, 30);
        if (!f || rd32(lh) != 0x04034b50) { err = "damaged zip"; return false; }
        f.seekg((std::streamoff)lho + 30 + rd16(lh + 26) + rd16(lh + 28));
        std::vector<uint8_t> comp(csize), data;
        f.read((char*)comp.data(), csize);
        if (!f) { err = "damaged zip"; return false; }
        if (method == 0) data.swap(comp);
        else if (method == 8)
        {
            if (!inflate(comp, data, usize)) { err = "damaged zip"; return false; }
        }
        else { err = "uses a compression type this program can't read"; return false; }
        if (data.size() != usize || crc32(data) != crc) { err = "damaged zip (checksum mismatch)"; return false; }
        if (!writeFile(outDir / rel, data.data(), data.size())) { err = "couldn't write " + u8(rel); return false; }
    }
    return true;
}

static int runProgram(std::wstring cmd)
{
    STARTUPINFOW si{};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi{};
    if (!CreateProcessW(nullptr, &cmd[0], nullptr, nullptr, FALSE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi)) return -1;
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 1;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return (int)code;
}

static std::wstring regString(HKEY root, const wchar_t* key, const wchar_t* value)
{
    wchar_t buf[2048];
    DWORD size = sizeof buf;
    if (RegGetValueW(root, key, value, RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ, nullptr, buf, &size) != ERROR_SUCCESS) return {};
    return buf;
}

static fs::path find7zip()
{
    std::vector<fs::path> tries;
    for (HKEY root : {HKEY_LOCAL_MACHINE, HKEY_CURRENT_USER})
        for (const wchar_t* v : {L"Path64", L"Path"})
        {
            std::wstring p = regString(root, L"SOFTWARE\\7-Zip", v);
            if (!p.empty()) tries.push_back(fs::path(p) / L"7z.exe");
        }
    for (const wchar_t* env : {L"ProgramFiles", L"ProgramFiles(x86)", L"ProgramW6432"})
    {
        wchar_t buf[MAX_PATH];
        if (GetEnvironmentVariableW(env, buf, MAX_PATH)) tries.push_back(fs::path(buf) / L"7-Zip" / L"7z.exe");
    }
    std::error_code ec;
    for (auto& t : tries)
        if (fs::exists(t, ec)) return t;
    return {};
}

static bool dirHasFiles(const fs::path& d)
{
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(d, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec)) return true;
    return false;
}

static bool isArchiveExt(const std::string& ext) { return ext == ".zip" || ext == ".rar" || ext == ".7z"; }

// Unpacks .zip itself; .rar/.7z (and zips it can't read) go to 7-Zip, then Windows' own tar.
static bool extractArchive(const fs::path& archive, const fs::path& outDir, std::string& err)
{
    std::error_code ec;
    fs::create_directories(outDir, ec);
    std::string ext = lower(u8(archive.extension()));
    if (ext == ".zip")
    {
        if (extractZip(archive, outDir, err)) return true;
        if (err == "password-protected") return false;
    }
    std::string why = err;
    fs::path sevenZip = find7zip();
    if (!sevenZip.empty())
    {
        fs::remove_all(outDir, ec);
        fs::create_directories(outDir, ec);
        int rc = runProgram(L"\"" + sevenZip.wstring() + L"\" x -y -bd \"-o" + outDir.wstring() + L"\" \"" + archive.wstring() + L"\"");
        if (rc == 0 && dirHasFiles(outDir)) return true;
    }
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    fs::path tar = fs::path(sys) / L"tar.exe";
    if (fs::exists(tar, ec))
    {
        fs::remove_all(outDir, ec);
        fs::create_directories(outDir, ec);
        int rc = runProgram(L"\"" + tar.wstring() + L"\" -xf \"" + archive.wstring() + L"\" -C \"" + outDir.wstring() + L"\"");
        if (rc == 0 && dirHasFiles(outDir)) return true;
    }
    err = !why.empty() ? why : "couldn't open this kind of archive";
    if (ext != ".zip") err += " (install 7-Zip from 7-zip.org and try again, or unzip it yourself into this folder)";
    return false;
}

// Archives inside archives (common with mod sites) are unpacked into a folder of the same name.
static void extractNested(const fs::path& dir, int depth)
{
    if (depth > 2) return;
    std::vector<fs::path> found;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(dir, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec) && isArchiveExt(lower(u8(it->path().extension())))) found.push_back(it->path());
    for (auto& a : found)
    {
        fs::path out = a.parent_path() / a.stem();
        if (fs::exists(out, ec)) out += L" (unpacked)";
        std::string err;
        if (extractArchive(a, out, err))
        {
            fs::remove(a, ec);
            extractNested(out, depth + 1);
        }
    }
}

// ---------------------------------------------------------------------------------------------
// Finding the game
// ---------------------------------------------------------------------------------------------
enum class Edition { Unknown, Enhanced, Legacy };

static const char* editionName(Edition e)
{
    return e == Edition::Enhanced ? "Enhanced" : e == Edition::Legacy ? "Legacy" : "unknown edition";
}

static bool isGameDir(const fs::path& d)
{
    std::error_code ec;
    return fs::exists(d / L"GTA5_Enhanced.exe", ec) || fs::exists(d / L"GTA5.exe", ec) || fs::exists(d / L"PlayGTAV.exe", ec);
}

static Edition editionOf(const fs::path& d)
{
    std::error_code ec;
    if (fs::exists(d / L"GTA5_Enhanced.exe", ec)) return Edition::Enhanced;
    if (fs::exists(d / L"GTA5.exe", ec)) return Edition::Legacy;
    return contains(lower(u8(d.filename())), "enhanced") ? Edition::Enhanced : Edition::Unknown;
}

static std::string readText(const fs::path& p)
{
    std::vector<uint8_t> d;
    if (!readFile(p, d)) return {};
    return std::string(d.begin(), d.end());
}

// Every "key" "value" pair in a Steam .vdf/.acf file with that key.
static std::vector<std::string> vdfValues(const std::string& text, const std::string& key)
{
    std::vector<std::string> out;
    std::string needle = "\"" + key + "\"";
    std::string low = lower(text);
    for (size_t pos = low.find(needle); pos != std::string::npos; pos = low.find(needle, pos + 1))
    {
        size_t a = text.find('"', pos + needle.size());
        if (a == std::string::npos) break;
        std::string v;
        size_t i = a + 1;
        for (; i < text.size() && text[i] != '"'; i++)
        {
            if (text[i] == '\\' && i + 1 < text.size()) i++;
            v += text[i];
        }
        out.push_back(v);
    }
    return out;
}

struct GameFound
{
    fs::path dir;
    Edition edition;
    std::string where;
};

static std::vector<GameFound> findGames()
{
    std::vector<fs::path> steamRoots;
    for (auto& r : {regString(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath"),
                    regString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\WOW6432Node\\Valve\\Steam", L"InstallPath"),
                    regString(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Valve\\Steam", L"InstallPath")})
        if (!r.empty()) steamRoots.push_back(fs::path(r));
    for (wchar_t drive = L'C'; drive <= L'H'; drive++)
    {
        std::wstring d = std::wstring(1, drive) + L":\\";
        steamRoots.push_back(d + L"Program Files (x86)\\Steam");
        steamRoots.push_back(d + L"Program Files\\Steam");
        steamRoots.push_back(d + L"Steam");
        steamRoots.push_back(d + L"SteamLibrary");
    }

    std::vector<fs::path> libraries;
    std::error_code ec;
    for (auto& root : steamRoots)
    {
        if (!fs::exists(root / L"steamapps", ec)) continue;
        libraries.push_back(root);
        std::string vdf = readText(root / L"steamapps" / L"libraryfolders.vdf");
        if (vdf.empty()) vdf = readText(root / L"config" / L"libraryfolders.vdf");
        for (auto& lib : vdfValues(vdf, "path")) libraries.push_back(P(lib));
    }

    std::vector<GameFound> found;
    std::set<std::wstring> seen;
    auto add = [&](const fs::path& dir, const std::string& where) {
        if (!isGameDir(dir)) return;
        std::wstring key = fs::weakly_canonical(dir, ec).wstring();
        std::transform(key.begin(), key.end(), key.begin(), ::towlower);
        if (!seen.insert(key).second) return;
        found.push_back({dir, editionOf(dir), where});
    };
    // Steam app ids: 3240220 = GTA V Enhanced, 271590 = GTA V (Legacy).
    for (auto& lib : libraries)
    {
        for (const char* id : {"3240220", "271590"})
        {
            std::string acf = readText(lib / L"steamapps" / (L"appmanifest_" + toWide(id) + L".acf"));
            for (auto& dir : vdfValues(acf, "installdir")) add(lib / L"steamapps" / L"common" / P(dir), "Steam");
        }
        add(lib / L"steamapps" / L"common" / L"Grand Theft Auto V Enhanced", "Steam");
        add(lib / L"steamapps" / L"common" / L"Grand Theft Auto V", "Steam");
    }
    // Not Steam? A few usual Rockstar Launcher / Epic places.
    for (wchar_t drive = L'C'; drive <= L'H'; drive++)
    {
        std::wstring d = std::wstring(1, drive) + L":\\";
        add(d + L"Program Files\\Rockstar Games\\Grand Theft Auto V Enhanced", "Rockstar Launcher");
        add(d + L"Program Files\\Rockstar Games\\Grand Theft Auto V", "Rockstar Launcher");
        add(d + L"Program Files\\Epic Games\\GTAV", "Epic Games");
        add(d + L"Program Files\\Epic Games\\GTAVEnhanced", "Epic Games");
    }
    std::stable_sort(found.begin(), found.end(), [](const GameFound& a, const GameFound& b) {
        return a.edition == Edition::Enhanced && b.edition != Edition::Enhanced;
    });
    return found;
}

static bool gameIsRunning()
{
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W e{};
    e.dwSize = sizeof e;
    bool running = false;
    for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e))
    {
        std::string n = lower(toUtf8(e.szExeFile));
        if (n == "gta5.exe" || n == "gta5_enhanced.exe" || n == "playgtav.exe") running = true;
    }
    CloseHandle(snap);
    return running;
}

// ---------------------------------------------------------------------------------------------
// The program's state
// ---------------------------------------------------------------------------------------------
static fs::path g_exeDir, g_inbox, g_game;
static Edition g_edition = Edition::Unknown;

static fs::path dataDir() { return g_game / L"SillyModInstaller"; }
static fs::path settingsFile() { return g_exeDir / L"SillyModInstaller.ini"; }

static void saveSettings()
{
    std::string s = "; Silly Mod Installer remembers your game folder here.\nGamePath=" + u8(g_game) + "\n";
    writeFile(settingsFile(), s.data(), s.size());
}

static fs::path savedGamePath()
{
    std::string text = readText(settingsFile());
    size_t p = text.find("GamePath=");
    if (p == std::string::npos) return {};
    size_t e = text.find_first_of("\r\n", p);
    return P(trim(text.substr(p + 9, e == std::string::npos ? std::string::npos : e - p - 9)));
}

// Install records: one line per file this program put in the game folder.
struct Record
{
    std::string mod, rel, backup;  // backup is empty when nothing was overwritten
};

static std::vector<Record> loadRecords()
{
    std::vector<Record> recs;
    std::string text = readText(dataDir() / L"installed.txt");
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string l = trim(text.substr(pos, e - pos));
        pos = e + 1;
        if (l.empty() || l[0] == '#') continue;
        size_t t1 = l.find('\t'), t2 = t1 == std::string::npos ? t1 : l.find('\t', t1 + 1);
        if (t1 == std::string::npos) continue;
        Record r;
        r.mod = l.substr(0, t1);
        r.rel = t2 == std::string::npos ? l.substr(t1 + 1) : l.substr(t1 + 1, t2 - t1 - 1);
        if (t2 != std::string::npos) r.backup = l.substr(t2 + 1);
        recs.push_back(r);
    }
    return recs;
}

static void saveRecords(const std::vector<Record>& recs)
{
    std::string s = "# Files Silly Mod Installer put in this game folder: mod<TAB>file<TAB>backup of what it replaced\n";
    for (auto& r : recs) s += r.mod + "\t" + r.rel + "\t" + r.backup + "\n";
    writeFile(dataDir() / L"installed.txt", s.data(), s.size());
}

static Record* findRecord(std::vector<Record>& recs, const std::string& rel)
{
    for (auto& r : recs)
        if (lower(r.rel) == lower(rel)) return &r;
    return nullptr;
}

// Switched-off mods live in <game>\SillyModInstaller\Disabled. list.txt has one line per file
// or folder: mod<TAB>file<TAB>why<TAB>kind, where why is "user" (switched off in the mod list)
// or "all" (the switch-everything-off button, which only switches back on what it switched off).
struct Off
{
    std::string group, rel, reason, kind;
};

static fs::path offDir() { return dataDir() / L"Disabled"; }

static std::vector<Off> loadOff()
{
    std::vector<Off> out;
    std::string text = readText(offDir() / L"list.txt");
    size_t pos = 0;
    while (pos < text.size())
    {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string l = trim(text.substr(pos, e - pos));
        pos = e + 1;
        if (l.empty() || l[0] == '#') continue;
        std::vector<std::string> f;
        for (size_t i = 0;;)
        {
            size_t t = l.find('\t', i);
            f.push_back(l.substr(i, t == std::string::npos ? std::string::npos : t - i));
            if (t == std::string::npos) break;
            i = t + 1;
        }
        Off o;
        if (f.size() == 1) { o.group = o.rel = f[0]; o.reason = "all"; }  // older one-column list
        else
        {
            o.group = f[0];
            o.rel = f[1];
            o.reason = f.size() > 2 ? f[2] : "user";
            o.kind = f.size() > 3 ? f[3] : "";
        }
        out.push_back(o);
    }
    return out;
}

static void saveOff(const std::vector<Off>& offs)
{
    std::string s = "# Switched-off mods: mod<TAB>file<TAB>user|all<TAB>kind. The files are in this folder.\n";
    for (auto& o : offs) s += o.group + "\t" + o.rel + "\t" + o.reason + "\t" + o.kind + "\n";
    writeFile(offDir() / L"list.txt", s.data(), s.size());
}

static bool allSwitchedOff()
{
    for (auto& o : loadOff())
        if (o.reason == "all") return true;
    return false;
}

static std::string timestamp()
{
    time_t t = time(nullptr);
    tm lt{};
    localtime_s(&lt, &t);
    char b[32];
    strftime(b, sizeof b, "%Y-%m-%d %H.%M.%S", &lt);
    return b;
}

// ---------------------------------------------------------------------------------------------
// Working out where a mod's files go
// ---------------------------------------------------------------------------------------------
struct Item
{
    fs::path abs, rel;
    std::string relLow, nameLow, ext, dirLow;
    std::string dir;  // dirLow with its original capitals, for messages
};

struct Copy
{
    fs::path src, dest;  // dest is relative to the game folder
};

struct Plan
{
    std::vector<Copy> copies;
    std::vector<std::string> openiv, programs, unknown, alternates;
    int devFiles = 0;  // SDK/sample/source files left out
    bool needsSHV = false, needsSHVDN = false, shipsSHV = false, shipsSHVDN = false;
};

static bool isDoc(const Item& f)
{
    static const std::set<std::string> exts = {".txt", ".md", ".pdf", ".url", ".htm", ".html", ".rtf", ".png", ".jpg",
                                               ".jpeg", ".gif", ".bmp", ".webp", ".doc", ".docx", ".mp4", ".lnk", ".nfo"};
    return exts.count(f.ext) || contains(f.nameLow, "readme") || contains(f.nameLow, "read me") ||
           contains(f.nameLow, "license") || contains(f.nameLow, "licence") || contains(f.nameLow, "changelog");
}
static bool isAssetExt(const std::string& e)
{
    static const std::set<std::string> exts = {".rpf", ".oiv", ".ytd", ".yft", ".ydr", ".ydd", ".ybn", ".ymap", ".ytyp",
                                               ".ycd", ".awc", ".ymt", ".meta", ".gxt2", ".dat", ".ypt", ".ynv", ".rel"};
    return exts.count(e) > 0;
}
static bool isProgramExt(const std::string& e) { return e == ".exe" || e == ".msi" || e == ".bat" || e == ".cmd" || e == ".ps1" || e == ".reg"; }
static bool isSHVDNFile(const std::string& n) { return startsWith(n, "scripthookvdotnet"); }
static bool isAnchorFile(const Item& f)
{
    return f.ext == ".asi" || f.nameLow == "scripthookv.dll" || f.nameLow == "dinput8.dll" || (isSHVDNFile(f.nameLow) && f.ext == ".dll");
}
// Folders of the game itself: a mod may only add files to them via OpenIV, never by copying.
static bool isProtectedTop(const std::string& firstLow)
{
    static const std::set<std::string> dirs = {"x64", "update", "mods", "redistributables", "_commonredist", "readme",
                                               "installers", "battleye", "be", "sillymodinstaller"};
    return dirs.count(firstLow) > 0;
}

static std::string firstPart(const fs::path& rel) { return rel.empty() ? std::string() : lower(u8(*rel.begin())); }

static std::vector<Item> listFiles(const fs::path& root)
{
    std::vector<Item> items;
    std::error_code ec;
    for (auto it = fs::recursive_directory_iterator(root, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
    {
        if (!it->is_regular_file(ec)) continue;
        Item f;
        f.abs = it->path();
        f.rel = f.abs.lexically_relative(root);
        f.relLow = lower(relKey(f.rel));
        f.nameLow = lower(u8(f.abs.filename()));
        f.ext = lower(u8(f.abs.extension()));
        f.dir = relKey(f.rel.parent_path());
        f.dirLow = lower(f.dir);
        items.push_back(f);
    }
    std::sort(items.begin(), items.end(), [](const Item& a, const Item& b) { return a.relLow < b.relLow; });
    return items;
}

// Is dir (lowercase, backslashes, "" = top) the folder of file, or one of its parents?
static bool under(const std::string& fileRelLow, const std::string& dirLow)
{
    return dirLow.empty() || startsWith(fileRelLow, dirLow + "\\");
}

struct Candidate
{
    std::string label;   // the folder in the download, for messages
    std::vector<Copy> copies;
    std::vector<std::string> openiv, programs;
    int score = 0;
};

// The words in a folder name ("GTAV_Enhanced v1.2" -> gtav, enhanced, v1, 2).
static std::set<std::string> words(const std::string& s)
{
    std::set<std::string> out;
    std::string w;
    for (char c : lower(s) + " ")
    {
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) w += c;
        else if (!w.empty()) { out.insert(w); w.clear(); }
    }
    return out;
}

// Higher is a better fit for this game. Folder names like "Enhanced"/"Legacy" decide editions.
static int scoreFor(const std::string& label)
{
    std::set<std::string> w = words(label);
    auto has = [&](std::initializer_list<const char*> list) {
        int n = 0;
        for (const char* x : list) n += (int)w.count(x);
        return n;
    };
    int s = 0;
    bool enh = has({"enhanced", "gen9"}) > 0 || contains(lower(label), "gen 9");
    bool leg = has({"legacy", "gen8"}) > 0;
    if (g_edition == Edition::Enhanced) s += enh ? 10 : leg ? -10 : 0;
    if (g_edition == Edition::Legacy) s += leg ? 10 : enh ? -10 : 0;
    s -= 4 * has({"optional", "old", "backup", "previous", "outdated", "alt", "alternative"});
    s -= 6 * has({"sdk", "sample", "samples", "example", "examples", "source", "src", "dev"});
    s += 2 * has({"main", "required", "core", "install", "latest"});
    return s;
}

// rel without its first n folders.
static fs::path dropParts(const fs::path& rel, size_t n)
{
    fs::path out;
    size_t i = 0;
    for (auto& part : rel)
        if (i++ >= n) out /= part;
    return out;
}
static size_t partCount(const std::string& dirLow)
{
    return dirLow.empty() ? 0 : (size_t)std::count(dirLow.begin(), dirLow.end(), '\\') + 1;
}

static void addTo(Candidate& c, const Item& f, const fs::path& sub, const fs::path& destPrefix)
{
    std::string first = firstPart(sub);
    if (std::distance(sub.begin(), sub.end()) == 1 && isDoc(f)) return;  // readme/screenshots next to the mod
    if (isProgramExt(f.ext)) { c.programs.push_back(u8(f.rel)); return; }
    if (f.ext == ".rpf" || f.ext == ".oiv" || first == "mods" || isProtectedTop(first)) { c.openiv.push_back(u8(f.rel)); return; }
    c.copies.push_back({f.abs, destPrefix / sub});
}

static Plan planSource(const fs::path& root)
{
    Plan plan;
    std::vector<Item> items = listFiles(root);
    std::set<std::string> used;

    // Developer folders (Script Hook V's SDK, samples, source code) aren't needed to play.
    auto isDev = [](const Item& f) {
        for (auto& part : f.rel.parent_path())
            for (auto& w : words(u8(part)))
                if (w == "sdk" || w == "sample" || w == "samples" || w == "example" || w == "examples" || w == "source" || w == "src")
                    return true;
        return false;
    };
    bool playable = false;
    for (auto& f : items)
        if (!isDev(f) && (isAnchorFile(f) || f.ext == ".cs" || f.ext == ".vb" || contains("\\" + f.dirLow + "\\", "\\scripts\\")))
            playable = true;
    if (playable)
    {
        size_t before = items.size();
        items.erase(std::remove_if(items.begin(), items.end(), isDev), items.end());
        plan.devFiles = (int)(before - items.size());
    }
    std::map<std::string, std::string> shown;  // folder (lowercase) -> as it's spelled
    for (auto& f : items)
    {
        fs::path acc;
        for (auto& part : f.rel.parent_path())
        {
            acc /= part;
            shown[lower(relKey(acc))] = relKey(acc);
        }
    }

    // 1. Anchor folders (where an .asi or Script Hook file lives) map onto the game folder.
    std::vector<std::string> anchors;
    for (auto& f : items)
        if (isAnchorFile(f) && std::find(anchors.begin(), anchors.end(), f.dirLow) == anchors.end()) anchors.push_back(f.dirLow);
    // 2. "scripts" folders (outside anchors) map onto <game>\scripts.
    std::vector<std::string> scriptDirs;
    for (auto& f : items)
    {
        fs::path acc;
        for (auto& part : f.rel.parent_path())
        {
            acc /= part;
            if (lower(u8(part)) != "scripts") continue;
            std::string k = lower(relKey(acc));
            bool inAnchor = false;
            for (auto& a : anchors)
                if (under(k + "\\x", a)) inAnchor = true;
            if (!inAnchor && std::find(scriptDirs.begin(), scriptDirs.end(), k) == scriptDirs.end()) scriptDirs.push_back(k);
        }
    }

    std::vector<Candidate> cands;
    auto deepest = [](const std::vector<std::string>& dirs, const std::string& relLow) -> int {
        int best = -1;
        for (int i = 0; i < (int)dirs.size(); i++)
            if (under(relLow, dirs[i]) && (best < 0 || dirs[i].size() > dirs[best].size())) best = i;
        return best;
    };
    for (auto& a : anchors)
    {
        Candidate c;
        c.label = a.empty() ? "(top folder)" : shown[a];
        cands.push_back(c);
    }
    for (auto& s : scriptDirs)
    {
        Candidate c;
        c.label = shown[s];
        cands.push_back(c);
    }
    for (auto& f : items)
    {
        int a = deepest(anchors, f.relLow);
        if (a >= 0)
        {
            addTo(cands[a], f, dropParts(f.rel, partCount(anchors[a])), fs::path());
            used.insert(f.relLow);
            continue;
        }
        int s = deepest(scriptDirs, f.relLow);
        if (s >= 0)
        {
            addTo(cands[anchors.size() + s], f, dropParts(f.rel, partCount(scriptDirs[s])), L"scripts");
            used.insert(f.relLow);
            plan.needsSHVDN = true;
        }
    }

    // 3. No anchor or scripts folder: loose ScriptHookVDotNet scripts go into <game>\scripts.
    if (anchors.empty() && scriptDirs.empty())
    {
        std::vector<const Item*> scripts;
        for (auto& f : items)
            if (f.ext == ".cs" || f.ext == ".vb" || (f.ext == ".dll" && fileMentions(f.abs, "ScriptHookVDotNet"))) scripts.push_back(&f);
        if (!scripts.empty())
        {
            // The deepest folder holding all of them is the script's folder.
            fs::path common = scripts[0]->rel.parent_path();
            for (auto* f : scripts)
                while (!common.empty() && !under(f->relLow, lower(relKey(common)))) common = common.parent_path();
            std::string commonLow = lower(relKey(common));
            Candidate c;
            c.label = common.empty() ? "(top folder)" : u8(common);
            for (auto& f : items)
            {
                if (!under(f.relLow, commonLow)) continue;
                addTo(c, f, dropParts(f.rel, partCount(commonLow)), L"scripts");
                used.insert(f.relLow);
            }
            cands.push_back(c);
            plan.needsSHVDN = true;
        }
    }

    // 4. Parts that would install the same file are alternative versions: keep the best fit.
    int n = (int)cands.size();
    std::vector<int> group(n);
    for (int i = 0; i < n; i++) group[i] = i;
    std::function<int(int)> findG = [&](int i) { return group[i] == i ? i : group[i] = findG(group[i]); };
    std::map<std::string, int> owner;
    for (int i = 0; i < n; i++)
        for (auto& c : cands[i].copies)
        {
            std::string k = lower(relKey(c.dest));
            auto it = owner.find(k);
            if (it == owner.end()) owner[k] = i;
            else group[findG(i)] = findG(it->second);
        }
    std::map<int, std::vector<int>> groups;
    for (int i = 0; i < n; i++) groups[findG(i)].push_back(i);
    std::vector<bool> keep(n, true);
    for (auto& [g, members] : groups)
    {
        (void)g;
        if (members.size() < 2) continue;
        for (int i : members) cands[i].score = scoreFor(cands[i].label);
        int best = members[0];
        for (int i : members)
            if (cands[i].score > cands[best].score) best = i;
        std::vector<int> tied;
        for (int i : members)
            if (cands[i].score == cands[best].score) tied.push_back(i);
        if (tied.size() > 1)
        {
            line();
            warn("This download has " + std::to_string(tied.size()) + " versions of the same mod. Which one do you want?");
            for (size_t k = 0; k < tied.size(); k++)
                line("     " + std::to_string(k + 1) + ". " + cands[tied[k]].label + "  (" + std::to_string(cands[tied[k]].copies.size()) + " files)");
            best = tied[0];
            for (;;)
            {
                std::string a = ask("     Pick a number (Enter = 1): ");
                if (a.empty()) break;
                int k = atoi(a.c_str());
                if (k >= 1 && k <= (int)tied.size()) { best = tied[k - 1]; break; }
            }
        }
        for (int i : members)
            if (i != best)
            {
                keep[i] = false;
                plan.alternates.push_back(cands[i].label);
            }
    }

    for (int i = 0; i < n; i++)
    {
        if (!keep[i]) continue;
        auto& c = cands[i];
        plan.copies.insert(plan.copies.end(), c.copies.begin(), c.copies.end());
        plan.openiv.insert(plan.openiv.end(), c.openiv.begin(), c.openiv.end());
        plan.programs.insert(plan.programs.end(), c.programs.begin(), c.programs.end());
    }

    // 5. Everything left over: game-file replacements (OpenIV), programs, or unknown.
    for (auto& f : items)
    {
        if (used.count(f.relLow) || isDoc(f)) continue;
        if (isAssetExt(f.ext) || f.ext == ".xml") plan.openiv.push_back(u8(f.rel));
        else if (isProgramExt(f.ext)) plan.programs.push_back(u8(f.rel));
        else plan.unknown.push_back(u8(f.rel));
    }

    // What the mod needs from the game folder.
    for (auto& c : plan.copies)
    {
        std::string name = lower(u8(c.dest.filename())), ext = lower(u8(c.dest.extension()));
        if (name == "scripthookv.dll") plan.shipsSHV = true;
        if (isSHVDNFile(name)) plan.shipsSHVDN = true;
        if (ext == ".asi" && !isSHVDNFile(name) && fileMentions(c.src, "ScriptHookV.dll")) plan.needsSHV = true;
    }
    if (plan.needsSHVDN) plan.needsSHV = true;
    return plan;
}

// ---------------------------------------------------------------------------------------------
// Installing
// ---------------------------------------------------------------------------------------------
static bool hasSHV() { std::error_code ec; return fs::exists(g_game / L"ScriptHookV.dll", ec); }
static bool hasLoader()
{
    std::error_code ec;
    for (const wchar_t* n : {L"dinput8.dll", L"version.dll", L"winmm.dll", L"xinput1_4.dll", L"xinput1_3.dll"})
        if (fs::exists(g_game / n, ec)) return true;
    return false;
}
static bool hasSHVDN() { std::error_code ec; return fs::exists(g_game / L"ScriptHookVDotNet.asi", ec); }

static void listSome(const std::string& head, const std::vector<std::string>& v, size_t max = 6)
{
    if (v.empty()) return;
    line("     " + head);
    for (size_t i = 0; i < v.size() && i < max; i++) line("       " + v[i]);
    if (v.size() > max) line("       ...and " + std::to_string(v.size() - max) + " more");
}

// Root files a mod may replace (with a backup). Other existing root files belong to the game.
static bool replaceableRootFile(const std::string& nameLow, const std::string& ext)
{
    static const std::set<std::string> exts = {".asi", ".ini", ".xml", ".json", ".txt", ".cfg", ".log"};
    return exts.count(ext) || nameLow == "scripthookv.dll" || nameLow == "dinput8.dll" || isSHVDNFile(nameLow);
}

static bool installPlan(const std::string& mod, const Plan& plan)
{
    std::vector<Record> recs = loadRecords();
    std::string stamp = timestamp();
    int added = 0, same = 0, failed = 0, refused = 0;
    std::error_code ec;
    for (auto& c : plan.copies)
    {
        std::string rel = relKey(c.dest), nameLow = lower(u8(c.dest.filename())), ext = lower(u8(c.dest.extension()));
        bool atRoot = std::distance(c.dest.begin(), c.dest.end()) == 1;
        if (isProtectedTop(firstPart(c.dest)) || ext == ".exe" || ext == ".rpf")
        {
            bad("Skipped " + rel + " (that's part of the game itself)");
            refused++;
            continue;
        }
        fs::path dest = g_game / c.dest;
        Record* rec = findRecord(recs, rel);
        bool exists = fs::exists(dest, ec);
        if (exists && sameFile(c.src, dest))
        {
            same++;
            if (rec) rec->mod = mod;
            else recs.push_back({mod, rel, ""});
            continue;
        }
        std::string backup;
        if (exists && !rec)
        {
            if (atRoot && !replaceableRootFile(nameLow, ext))
            {
                bad("Skipped " + rel + " (it would replace one of the game's own files)");
                refused++;
                continue;
            }
            backup = "Backups\\" + stamp + "\\" + rel;
            fs::create_directories((dataDir() / P(backup)).parent_path(), ec);
            copyFile(dest, dataDir() / P(backup), ec);
            if (ec)
            {
                bad("Couldn't back up " + rel + ", so it was left alone: " + ec.message());
                failed++;
                continue;
            }
        }
        fs::create_directories(dest.parent_path(), ec);
        copyFile(c.src, dest, ec);
        if (ec)
        {
            std::error_code ec2;
            if (!backup.empty()) fs::remove(dataDir() / P(backup), ec2);
            bad("Couldn't copy " + rel + ": " + ec.message());
            failed++;
            continue;
        }
        added++;
        if (rec) rec->mod = mod;
        else recs.push_back({mod, rel, backup});
        if (!backup.empty()) line("       replaced " + rel + " (old one backed up)");
    }
    saveRecords(recs);
    std::string msg = std::to_string(added) + " file(s) installed";
    if (same) msg += ", " + std::to_string(same) + " already up to date";
    if (failed || refused)
    {
        warn(mod + ": " + msg + ", " + std::to_string(failed + refused) + " skipped (see above).");
        if (failed) line("       Tip: close the game and the Rockstar launcher, then try again.");
    }
    else good(mod + ": " + msg + ".");
    return failed == 0 && (added + same) > 0;
}

static void showPlan(const std::string& mod, const Plan& plan)
{
    line();
    title("== " + mod + " ==");
    std::vector<std::string> files;
    for (auto& c : plan.copies) files.push_back(relKey(c.dest));
    if (!files.empty()) listSome("Will install " + std::to_string(files.size()) + " file(s) into the game folder:", files, 12);
    if (plan.devFiles) line("     Leaving out " + std::to_string(plan.devFiles) + " developer file(s) (SDK, samples, source code): not needed to play.");
    if (!plan.alternates.empty()) listSome("Not using these other versions:", plan.alternates);
    if (!plan.openiv.empty())
        listSome("NOT installed - these replace or add game files, which needs OpenIV (openiv.com) or the mod's own instructions:", plan.openiv);
    if (!plan.programs.empty()) listSome("NOT installed - programs/installers (run them yourself only if you trust them):", plan.programs);
    if (!plan.unknown.empty()) listSome("NOT installed - not sure where these go:", plan.unknown);
    if (plan.needsSHV && !plan.shipsSHV && !hasSHV()) warn("This mod needs Script Hook V, which isn't installed yet (menu option G).");
    if (plan.needsSHVDN && !plan.shipsSHVDN && !hasSHVDN())
        warn("This mod needs ScriptHookVDotNet, which isn't installed yet (menu option G).");
}

static fs::path workDir()
{
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    return fs::path(tmp) / L"SillyModInstaller" / std::to_wstring(GetCurrentProcessId());
}

static std::string modName(const fs::path& src)
{
    std::error_code ec;
    return u8(fs::is_directory(src, ec) ? src.filename() : src.stem());
}

// Unpacks or copies one source into a fresh work folder. Returns the folder, or empty on failure.
static fs::path prepare(const std::vector<fs::path>& srcs, const std::string& mod)
{
    std::error_code ec;
    fs::path work = workDir() / P(mod);
    fs::remove_all(work, ec);
    fs::create_directories(work, ec);
    for (auto& src : srcs)
    {
        std::string ext = lower(u8(src.extension()));
        if (fs::is_directory(src, ec)) copyTree(src, work, ec);
        else if (isArchiveExt(ext))
        {
            std::string err;
            if (!extractArchive(src, work, err))
            {
                bad(u8(src.filename()) + ": couldn't unpack it: " + err);
                return {};
            }
        }
        else copyFile(src, work / src.filename(), ec);
        if (ec)
        {
            bad(u8(src.filename()) + ": couldn't read it: " + ec.message());
            return {};
        }
    }
    extractNested(work, 0);
    return work;
}

static void checkEditionName(const std::string& mod)
{
    std::string l = lower(mod);
    if (g_edition == Edition::Enhanced && contains(l, "legacy"))
        warn("The name says \"Legacy\" but your game is GTA V Enhanced. Make sure this is the Enhanced version.");
    if (g_edition == Edition::Legacy && contains(l, "enhanced"))
        warn("The name says \"Enhanced\" but your game is GTA V Legacy. Make sure this is the Legacy version.");
}

// Returns true if it installed.
static bool installSource(const std::vector<fs::path>& srcs, const std::string& mod, bool confirm)
{
    std::error_code ec;
    if (srcs.size() == 1 && lower(u8(srcs[0].extension())) == ".oiv")
    {
        line();
        title("== " + mod + " ==");
        warn("This is an OpenIV package (.oiv). Open it with OpenIV's Package Installer (openiv.com);");
        line("       it changes the game's own archives, which this program never does.");
        return false;
    }
    fs::path work = prepare(srcs, mod);
    if (work.empty()) return false;
    Plan plan = planSource(work);
    showPlan(mod, plan);
    checkEditionName(mod);
    bool ok = false;
    if (plan.copies.empty())
        warn("Nothing here can be installed automatically.");
    else if (gameIsRunning())
        bad("GTA V is running. Close the game first, then try again.");
    else if (!confirm || askYes("     Install it?"))
        ok = installPlan(mod, plan);
    else line("     Skipped.");
    fs::remove_all(work, ec);
    return ok;
}

// The inbox folder: each archive or folder is one mod; loose files are grouped by name
// (e.g. MyMod.asi + MyMod.ini).
static void installInbox()
{
    std::error_code ec;
    fs::create_directories(g_inbox, ec);
    std::vector<fs::path> entries;
    std::map<std::string, std::vector<fs::path>> loose;
    for (auto& e : fs::directory_iterator(g_inbox, ec))
    {
        std::string name = lower(u8(e.path().filename()));
        if (name == "installed" || name.empty() || name[0] == '.' || name == "desktop.ini") continue;
        std::string ext = lower(u8(e.path().extension()));
        if (e.is_directory(ec) || isArchiveExt(ext) || ext == ".oiv") entries.push_back(e.path());
        else if (!isDoc(Item{e.path(), {}, {}, name, ext, {}, {}})) loose[u8(e.path().stem())].push_back(e.path());
    }
    if (entries.empty() && loose.empty())
    {
        line();
        warn("The \"Mods To Install\" folder is empty.");
        line("       Put the mods you downloaded (.zip, .rar, .7z, folders, .asi files...) in:");
        line("       " + u8(g_inbox));
        line("       then choose this option again. Option O opens the folder for you.");
        return;
    }
    std::sort(entries.begin(), entries.end());
    fs::path done = g_inbox / L"Installed";
    auto moveDone = [&](const fs::path& p) {
        fs::create_directories(done, ec);
        fs::path to = done / p.filename();
        for (int i = 2; fs::exists(to, ec); i++) to = done / (p.stem().wstring() + L" (" + std::to_wstring(i) + L")" + p.extension().wstring());
        fs::rename(p, to, ec);
    };
    int ok = 0, total = 0;
    for (auto& e : entries)
    {
        total++;
        if (installSource({e}, modName(e), true)) { ok++; moveDone(e); }
    }
    for (auto& [stem, files] : loose)
    {
        total++;
        if (installSource(files, stem, true))
        {
            ok++;
            for (auto& f : files) moveDone(f);
        }
    }
    line();
    line("Done: " + std::to_string(ok) + " of " + std::to_string(total) + " mod(s) installed. Installed downloads were moved to");
    line("\"Mods To Install\\Installed\" so they aren't installed twice.");
    if (allSwitchedOff()) warn("Mods are switched OFF right now (option F). Switch them back on to play with them.");
}

static bool installTrainer()
{
    HRSRC r = FindResourceW(nullptr, L"TRAINER_ASI", MAKEINTRESOURCEW(10));  // RT_RCDATA
    if (!r) return false;
    HGLOBAL g = LoadResource(nullptr, r);
    const void* data = LockResource(g);
    DWORD size = SizeofResource(nullptr, r);
    std::error_code ec;
    fs::path tmp = workDir() / L"trainer-src";
    fs::create_directories(tmp, ec);
    if (!writeFile(tmp / L"SillyTrainer.asi", data, size)) return false;
    bool ok = installSource({tmp / L"SillyTrainer.asi"}, "SillyTrainer", true);
    fs::remove_all(tmp, ec);
    if (ok) line("     In story mode press F6 for vehicles and F7 for characters and powers.");
    return ok;
}

static bool trainerEmbedded() { return FindResourceW(nullptr, L"TRAINER_ASI", MAKEINTRESOURCEW(10)) != nullptr; }

// ---------------------------------------------------------------------------------------------
// Uninstall, on/off switch, status
// ---------------------------------------------------------------------------------------------
static void removeEmptyParents(fs::path d)
{
    std::error_code ec;
    while (!d.empty() && d != g_game && d.wstring().size() > g_game.wstring().size())
    {
        if (!fs::is_empty(d, ec) || ec) break;
        fs::remove(d, ec);
        d = d.parent_path();
    }
}

static std::vector<std::string> modsInRecords(const std::vector<Record>& recs)
{
    std::vector<std::string> mods;
    for (auto& r : recs)
        if (std::find(mods.begin(), mods.end(), r.mod) == mods.end()) mods.push_back(r.mod);
    return mods;
}

static void uninstallMenu()
{
    std::vector<Record> recs = loadRecords();
    std::vector<std::string> mods = modsInRecords(recs);
    if (mods.empty())
    {
        line();
        line("Nothing has been installed with this program yet. (Option 5 can switch off mods");
        line("installed some other way.)");
        return;
    }
    line();
    title("Which mod do you want to remove?");
    for (size_t i = 0; i < mods.size(); i++)
    {
        int n = 0;
        for (auto& r : recs) n += r.mod == mods[i];
        line("  " + std::to_string(i + 1) + ". " + mods[i] + "  (" + std::to_string(n) + " files)");
    }
    int k = atoi(ask("Number (Enter = cancel): ").c_str());
    if (k < 1 || k > (int)mods.size()) return;
    std::string mod = mods[k - 1];
    if (gameIsRunning()) { bad("GTA V is running. Close the game first."); return; }
    if (!askYes("Remove " + mod + " and put back anything it replaced?")) return;
    std::vector<Record> keep;
    std::vector<Off> offs = loadOff();
    int removed = 0, restored = 0;
    std::error_code ec;
    for (auto& r : recs)
    {
        if (r.mod != mod) { keep.push_back(r); continue; }
        fs::path dest = g_game / P(r.rel);
        fs::remove(dest, ec);
        // A switched-off copy goes too.
        for (size_t i = 0; i < offs.size(); i++)
            if (lower(offs[i].rel) == lower(r.rel))
            {
                fs::remove(offDir() / P(r.rel), ec);
                removeEmptyParents((offDir() / P(r.rel)).parent_path());
                offs.erase(offs.begin() + i);
                break;
            }
        if (!r.backup.empty() && fs::exists(dataDir() / P(r.backup), ec))
        {
            fs::rename(dataDir() / P(r.backup), dest, ec);
            if (!ec) restored++;
        }
        else removeEmptyParents(dest.parent_path());
        removed++;
    }
    saveRecords(keep);
    saveOff(offs);
    good(mod + " removed (" + std::to_string(removed) + " files, " + std::to_string(restored) + " original files put back).");
}

// ---------------------------------------------------------------------------------------------
// Finding every mod already in the game folder, however it was installed
// ---------------------------------------------------------------------------------------------
struct ModEntry
{
    std::string name, kind;
    std::vector<std::string> rels;  // files/folders, relative to the game folder
    bool on = true, core = false, forOnline = false;
};

static bool isLibraryName(const std::string& low)
{
    for (const char* l : {"nativeui", "lemonui", "ifruitaddon", "scripthookvdotnet"})
        if (startsWith(low, l)) return true;
    return false;
}

static std::vector<ModEntry> scanMods()
{
    std::vector<ModEntry> out;
    std::error_code ec;

    // Files this program installed are grouped by the mod they came with.
    std::vector<Record> recs = loadRecords();
    std::set<std::string> covered;  // lowercase paths of recorded files and every folder above them
    for (auto& r : recs)
    {
        if (!fs::exists(g_game / P(r.rel), ec)) continue;
        fs::path acc;
        for (auto& part : P(r.rel))
        {
            acc /= part;
            covered.insert(lower(relKey(acc)));
        }
    }
    auto isCovered = [&](const std::string& rel) { return covered.count(lower(rel)) > 0; };
    for (auto& m : modsInRecords(recs))
    {
        ModEntry e;
        e.name = m;
        e.kind = "installed with this program";
        for (auto& r : recs)
            if (r.mod == m && fs::exists(g_game / P(r.rel), ec))
            {
                e.rels.push_back(r.rel);
                std::string n = lower(u8(P(r.rel).filename()));
                if (n == "scripthookv.dll" || n == "scripthookvdotnet.asi") e.core = true;
            }
        if (e.core) e.kind = "needed by other mods";
        if (!e.rels.empty()) out.push_back(e);
    }

    // Everything else, by the usual way mods are laid out.
    struct Entry
    {
        std::string rel, nameLow, stemLow, ext;
        bool dir, taken = false;
    };
    auto listDir = [&](const fs::path& d, const std::string& prefix) {
        std::vector<Entry> v;
        for (auto& it : fs::directory_iterator(d, ec))
        {
            Entry e;
            e.rel = prefix + u8(it.path().filename());
            e.nameLow = lower(u8(it.path().filename()));
            e.dir = it.is_directory(ec);
            e.stemLow = e.dir ? e.nameLow : lower(u8(it.path().stem()));
            e.ext = e.dir ? "" : lower(u8(it.path().extension()));
            if (!isCovered(e.rel)) v.push_back(e);
        }
        std::sort(v.begin(), v.end(), [](const Entry& a, const Entry& b) { return a.nameLow < b.nameLow; });
        return v;
    };
    std::vector<Entry> root = listDir(g_game, "");
    std::vector<Entry> scripts;
    if (fs::is_directory(g_game / L"scripts", ec)) scripts = listDir(g_game / L"scripts", "scripts\\");

    auto settingsExt = [](const std::string& e) {
        return e == ".ini" || e == ".xml" || e == ".json" || e == ".cfg" || e == ".txt" || e == ".log";
    };
    // A mod's settings files share its name; its data folder starts with its name.
    auto gather = [&](std::vector<Entry>& list, ModEntry& m, const std::string& stem, bool rootLevel) {
        for (auto& e : list)
        {
            if (e.taken) continue;
            bool mine = (!e.dir && e.stemLow == stem && settingsExt(e.ext)) ||
                        (e.dir && stem.size() >= 3 && startsWith(e.nameLow, stem) &&
                         !(rootLevel && (isProtectedTop(e.nameLow) || e.nameLow == "scripts")));
            if (mine) { e.taken = true; m.rels.push_back(e.rel); }
        }
    };

    ModEntry shv{"Script Hook V", "needed by other mods", {}, true, true};
    ModEntry shvdn{"ScriptHookVDotNet", "needed by script mods", {}, true, true};
    for (auto& e : root)
    {
        if (e.dir) continue;
        if (e.nameLow == "scripthookv.dll" || e.nameLow == "dinput8.dll") { e.taken = true; shv.rels.push_back(e.rel); }
        else if (isSHVDNFile(e.nameLow) && (e.ext == ".asi" || e.ext == ".dll" || e.ext == ".ini"))
        {
            e.taken = true;
            shvdn.rels.push_back(e.rel);
        }
    }
    if (!shv.rels.empty()) out.push_back(shv);
    if (!shvdn.rels.empty()) out.push_back(shvdn);

    for (auto& e : root)
    {
        if (e.taken || e.dir || e.ext != ".asi") continue;
        ModEntry m;
        m.name = u8(P(e.rel).stem());
        m.kind = e.stemLow == "openiv" ? "loads the \"mods\" folder" : ".asi mod";
        m.rels.push_back(e.rel);
        e.taken = true;
        gather(root, m, e.stemLow, true);
        out.push_back(m);
    }
    for (auto& e : scripts)
    {
        if (e.taken || e.dir || !(e.ext == ".cs" || e.ext == ".vb" || e.ext == ".dll")) continue;
        ModEntry m;
        m.name = u8(P(e.rel).stem());
        m.kind = isLibraryName(e.stemLow) ? "script library that other scripts use" : "script";
        m.rels.push_back(e.rel);
        e.taken = true;
        for (auto& o : scripts)  // the same script as .cs and .dll, e.g.
            if (!o.taken && !o.dir && o.stemLow == e.stemLow && (o.ext == ".cs" || o.ext == ".vb" || o.ext == ".dll" || o.ext == ".pdb"))
            {
                o.taken = true;
                m.rels.push_back(o.rel);
            }
        gather(scripts, m, e.stemLow, false);
        out.push_back(m);
    }
    ModEntry rest{"Other files in the scripts folder", "settings/data for scripts", {}, true, false};
    for (auto& e : scripts)
        if (!e.taken) rest.rels.push_back(e.rel);
    if (!rest.rels.empty()) out.push_back(rest);
    if (fs::is_directory(g_game / L"mods", ec) && !fs::is_empty(g_game / L"mods", ec) && !isCovered("mods"))
        out.push_back({"\"mods\" folder (OpenIV)", "game-file replacements: cars, maps, textures...", {"mods"}, true, false});

    // Mods that are switched off.
    std::vector<Off> offs = loadOff();
    for (auto& o : offs)
    {
        auto it = std::find_if(out.begin(), out.end(), [&](const ModEntry& m) { return !m.on && m.name == o.group; });
        if (it == out.end())
        {
            ModEntry m;
            m.name = o.group;
            m.kind = o.kind;
            m.on = false;
            out.push_back(m);
            it = out.end() - 1;
        }
        it->rels.push_back(o.rel);
        if (o.reason == "all") it->forOnline = true;
        std::string n = lower(u8(P(o.rel).filename()));
        if (n == "scripthookv.dll" || n == "scripthookvdotnet.asi") it->core = true;
    }

    std::stable_sort(out.begin(), out.end(), [](const ModEntry& a, const ModEntry& b) {
        if (a.core != b.core) return a.core;
        return lower(a.name) < lower(b.name);
    });
    return out;
}

static int disableMod(const ModEntry& m, const std::string& reason, std::vector<Off>& offs)
{
    std::error_code ec;
    int moved = 0;
    for (auto& rel : m.rels)
    {
        fs::path from = g_game / P(rel), to = offDir() / P(rel);
        if (fs::exists(to, ec))
        {
            bad(m.name + ": an older switched-off copy of " + rel + " is in the way in " + u8(offDir()) + "; delete it there and retry.");
            continue;
        }
        fs::create_directories(to.parent_path(), ec);
        fs::rename(from, to, ec);
        if (ec) { bad("Couldn't move " + rel + ": " + ec.message()); continue; }
        offs.push_back({m.name, rel, reason, m.kind});
        removeEmptyParents(from.parent_path());
        moved++;
    }
    return moved;
}

// Switches back on the switched-off files that match.
static int enableWhere(const std::function<bool(const Off&)>& match, std::vector<Off>& offs)
{
    std::error_code ec;
    int moved = 0;
    std::vector<Off> left;
    for (auto& o : offs)
    {
        if (!match(o)) { left.push_back(o); continue; }
        fs::path from = offDir() / P(o.rel), to = g_game / P(o.rel);
        if (!fs::exists(from, ec)) continue;  // gone: nothing to put back
        if (fs::exists(to, ec))
        {
            bad(o.rel + " is already in the game folder (a newer copy?). The switched-off one stays in " + u8(offDir()));
            left.push_back(o);
            continue;
        }
        fs::create_directories(to.parent_path(), ec);
        fs::rename(from, to, ec);
        if (ec) { bad("Couldn't move " + o.rel + " back: " + ec.message()); left.push_back(o); continue; }
        removeEmptyParents(from.parent_path());
        moved++;
    }
    offs = left;
    return moved;
}

static void switchOff()
{
    if (gameIsRunning()) { bad("GTA V is running. Close the game first."); return; }
    std::vector<ModEntry> mods = scanMods();
    std::vector<Off> offs = loadOff();
    int moved = 0, n = 0;
    for (auto& m : mods)
        if (m.on) { moved += disableMod(m, "all", offs); n++; }
    saveOff(offs);
    line();
    if (n == 0) { line("No switched-on mods found in the game folder."); return; }
    good("All mods switched OFF (" + std::to_string(n) + " mods, " + std::to_string(moved) + " files put away). The game is back to normal.");
    line("       Choose F again to switch them back on for story mode.");
}

static void switchOn()
{
    if (gameIsRunning()) { bad("GTA V is running. Close the game first."); return; }
    std::vector<Off> offs = loadOff();
    int moved = enableWhere([](const Off& o) { return o.reason == "all"; }, offs);
    saveOff(offs);
    line();
    good("Mods switched back ON (" + std::to_string(moved) + " files back in place). Have fun in story mode!");
    if (!offs.empty()) line("       Mods you switched off one by one (option 5) stay off.");
}

// Option 5: every mod in the game folder, each one switchable on and off.
static void manageMods()
{
    for (;;)
    {
        std::vector<ModEntry> mods = scanMods();
        line();
        title("Mods in your game folder (" + u8(g_game) + ")");
        if (mods.empty())
        {
            line("  No mods found. (I look for .asi files, Script Hook V, ScriptHookVDotNet, the scripts");
            line("  folder and the OpenIV \"mods\" folder.)");
            return;
        }
        for (size_t i = 0; i < mods.size(); i++)
        {
            auto& m = mods[i];
            std::string num = std::to_string(i + 1);
            num.insert(0, num.size() < 2 ? " " : "");
            color(m.on ? 10 : 8);
            say("  " + num + "  " + (m.on ? "ON " : "OFF") + "  ");
            color(7);
            std::string extra = m.kind;
            if (m.rels.size() > 1) extra += (extra.empty() ? "" : ", ") + std::to_string(m.rels.size()) + " files";
            if (m.forOnline) extra += ", switched off with F";
            line(m.name + (extra.empty() ? "" : "  (" + extra + ")"));
        }
        line();
        line("  Type a number to switch that mod on/off, D + number for details (e.g. D3),");
        std::string a = lower(ask("  A = all off, N = all on, Enter = back: "));
        if (a.empty() || g_eof) return;
        if (gameIsRunning()) { bad("GTA V is running. Close the game first."); continue; }
        std::vector<Off> offs = loadOff();
        if (a == "a")
        {
            int n = 0;
            for (auto& m : mods)
                if (m.on) { disableMod(m, "user", offs); n++; }
            saveOff(offs);
            good(std::to_string(n) + " mod(s) switched off.");
            continue;
        }
        if (a == "n")
        {
            int moved = enableWhere([](const Off&) { return true; }, offs);
            saveOff(offs);
            good("Everything switched back on (" + std::to_string(moved) + " files).");
            continue;
        }
        bool details = a[0] == 'd';
        int k = atoi(a.c_str() + (details ? 1 : 0));
        if (k < 1 || k > (int)mods.size()) continue;
        ModEntry& m = mods[k - 1];
        if (details)
        {
            listSome(m.name + (m.on ? " is ON. Its files:" : " is OFF. Its files (put away in " + u8(offDir()) + "):"), m.rels, 50);
            pause();
            continue;
        }
        if (m.on)
        {
            if (m.core && !askYes("     Other mods need " + m.name + ": with it off, they won't load either. Switch it off?", false)) continue;
            int moved = disableMod(m, "user", offs);
            saveOff(offs);
            if (moved) good(m.name + " switched OFF.");
        }
        else
        {
            std::string name = m.name;
            int moved = enableWhere([&](const Off& o) { return o.group == name; }, offs);
            saveOff(offs);
            if (moved) good(name + " switched ON.");
        }
    }
}

static void showInstalled()
{
    line();
    title("Mods installed with this program:");
    std::vector<Record> recs = loadRecords();
    std::vector<std::string> mods = modsInRecords(recs);
    if (mods.empty()) line("  (none yet)");
    for (auto& m : mods)
    {
        std::vector<std::string> files;
        for (auto& r : recs)
            if (r.mod == m) files.push_back(r.rel + (r.backup.empty() ? "" : "  (replaced an older file, backed up)"));
        listSome(m + ":", files, 8);
    }
    line();
    line("  Option 5 lists every mod in the game folder, however it was installed, and switches");
    line("  them on and off one at a time.");
    if (allSwitchedOff()) warn("Mods are switched OFF right now (option F).");
}

// ---------------------------------------------------------------------------------------------
// Restore to a clean install: every file and folder in the game folder that isn't part of the
// game is moved out (or deleted), then Steam re-checks the game's own files.
// ---------------------------------------------------------------------------------------------
// The company a .dll/.exe says it's from (its version info), or "" if it doesn't say.
static std::string fileCompany(const fs::path& p)
{
    DWORD dummy = 0, size = GetFileVersionInfoSizeW(p.c_str(), &dummy);
    if (!size) return {};
    std::vector<uint8_t> buf(size);
    if (!GetFileVersionInfoW(p.c_str(), 0, size, buf.data())) return {};
    struct Lang { WORD lang, cp; }* langs = nullptr;
    UINT len = 0;
    std::vector<std::wstring> keys;
    if (VerQueryValueW(buf.data(), L"\\VarFileInfo\\Translation", (void**)&langs, &len))
        for (UINT i = 0; i < len / sizeof(Lang); i++)
        {
            wchar_t k[64];
            swprintf(k, 64, L"\\StringFileInfo\\%04x%04x\\CompanyName", langs[i].lang, langs[i].cp);
            keys.push_back(k);
        }
    keys.push_back(L"\\StringFileInfo\\040904b0\\CompanyName");
    keys.push_back(L"\\StringFileInfo\\040904e4\\CompanyName");
    for (auto& k : keys)
    {
        wchar_t* val = nullptr;
        if (VerQueryValueW(buf.data(), k.c_str(), (void**)&val, &len) && val && len > 1) return trim(toUtf8(val));
    }
    return {};
}

// Companies whose files ship with GTA V (the game, its graphics/upscaling libraries, Steam, video).
static bool trustedCompany(const std::string& company)
{
    std::string c = lower(company);
    for (const char* t : {"rockstar", "take-two", "take two", "nvidia", "advanced micro devices", "amd", "valve", "microsoft",
                          "rad game tools", "epic games", "intel", "oodle", "battleye", "google"})
        if (contains(c, t)) return true;
    return false;
}

enum class Verdict { Game, Remove, Unsure };
struct CleanItem
{
    std::string rel, why;
    Verdict verdict;
    uint64_t bytes = 0;
};

static uint64_t sizeOf(const fs::path& p)
{
    std::error_code ec;
    if (!fs::is_directory(p, ec)) return fs::file_size(p, ec);
    uint64_t total = 0;
    for (auto it = fs::recursive_directory_iterator(p, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_regular_file(ec)) total += it->file_size(ec);
    return total;
}

static std::string niceSize(uint64_t b)
{
    char buf[32];
    if (b >= 1024ull * 1024 * 1024) snprintf(buf, sizeof buf, "%.1f GB", b / 1073741824.0);
    else if (b >= 1024 * 1024) snprintf(buf, sizeof buf, "%.1f MB", b / 1048576.0);
    else snprintf(buf, sizeof buf, "%.0f KB", b / 1024.0 + 0.5);
    return buf;
}

// Looks at everything at the top of the game folder and decides what belongs to the game.
static std::vector<CleanItem> classifyGameFolder()
{
    std::vector<CleanItem> out;
    std::error_code ec;
    // Everything the mod list knows about (whatever is switched on), by its top-level name.
    std::map<std::string, std::string> modTop;
    for (auto& m : scanMods())
        if (m.on)
            for (auto& r : m.rels) modTop.emplace(firstPart(P(r)), m.name);

    static const std::set<std::string> gameDirs = {"x64", "update", "readme", "installers", "redistributables",
                                                   "_commonredist", "battleye", "be", "d3d12"};
    static const std::set<std::string> modDlls = {"scripthookv.dll", "dinput8.dll", "dinput.dll", "version.dll", "winmm.dll",
                                                  "xinput1_3.dll", "xinput1_4.dll", "xinput9_1_0.dll", "dsound.dll", "d3d9.dll",
                                                  "d3d10.dll", "d3d11.dll", "d3d12.dll", "dxgi.dll", "opengl32.dll", "winhttp.dll"};
    static const std::set<std::string> leftoverExts = {".ini", ".log", ".cfg", ".toml", ".json", ".txt", ".xml", ".md",
                                                       ".zip", ".rar", ".7z", ".oiv", ".bak", ".backup", ".old", ".orig",
                                                       ".fx", ".fxh", ".asi", ".cs", ".vb", ".pdb", ".lib", ".png", ".jpg"};
    for (auto& e : fs::directory_iterator(g_game, ec))
    {
        CleanItem it;
        it.rel = u8(e.path().filename());
        std::string low = lower(it.rel), ext = lower(u8(e.path().extension()));
        bool dir = e.is_directory(ec);
        auto mod = modTop.find(low);
        if (low == "sillymodinstaller") { it.verdict = Verdict::Remove; it.why = "Silly Mod Installer's backups and switched-off mods"; }
        else if (mod != modTop.end()) { it.verdict = Verdict::Remove; it.why = "mod: " + mod->second; }
        else if (dir && gameDirs.count(low)) { it.verdict = Verdict::Game; it.why = "game folder"; }
        else if (dir)
        {
            // A folder of the game holds .rpf archives or programs signed by the game's makers.
            bool gameFiles = false, unsignedBinaries = false;
            int n = 0;
            for (auto w = fs::recursive_directory_iterator(e.path(), ec); !ec && w != fs::recursive_directory_iterator() && n < 20000; w.increment(ec), n++)
            {
                if (!w->is_regular_file(ec)) continue;
                std::string x = lower(u8(w->path().extension()));
                if (x == ".rpf") gameFiles = true;
                else if (x == ".dll" || x == ".exe")
                {
                    std::string co = fileCompany(w->path());
                    if (trustedCompany(co)) gameFiles = true;
                    else if (co.empty()) unsignedBinaries = true;
                }
                if (gameFiles) break;
            }
            if (gameFiles) { it.verdict = Verdict::Game; it.why = "holds game files"; }
            else if (unsignedBinaries) { it.verdict = Verdict::Unsure; it.why = "folder with programs that don't say who made them"; }
            else { it.verdict = Verdict::Remove; it.why = "folder that isn't part of the game"; }
        }
        else if (modDlls.count(low) || isSHVDNFile(low)) { it.verdict = Verdict::Remove; it.why = "mod loader / plugin"; }
        else if (ext == ".dll" || ext == ".exe")
        {
            std::string co = fileCompany(e.path());
            if (trustedCompany(co)) { it.verdict = Verdict::Game; it.why = co; }
            else if (ext == ".dll" && !co.empty()) { it.verdict = Verdict::Remove; it.why = "made by " + co + ", not part of the game"; }
            else { it.verdict = Verdict::Unsure; it.why = co.empty() ? "doesn't say who made it" : "program made by " + co; }
        }
        else if (ext == ".rpf" || ext == ".vdf") { it.verdict = Verdict::Game; it.why = "game file"; }
        else if (leftoverExts.count(ext)) { it.verdict = Verdict::Remove; it.why = "settings, log or leftover file (not the game's)"; }
        else { it.verdict = Verdict::Unsure; it.why = "unknown file type"; }
        if (it.verdict != Verdict::Game) it.bytes = sizeOf(e.path());
        out.push_back(it);
    }
    std::sort(out.begin(), out.end(), [](const CleanItem& a, const CleanItem& b) { return lower(a.rel) < lower(b.rel); });
    return out;
}

static fs::path removedRoot() { return g_exeDir / L"Removed from GTA V"; }

// rename, or copy + delete when the destination is on another drive.
static bool moveItem(const fs::path& from, const fs::path& to, std::string& err)
{
    std::error_code ec;
    fs::create_directories(to.parent_path(), ec);
    fs::rename(from, to, ec);
    if (!ec) return true;
    if (fs::is_directory(from, ec)) copyTree(from, to, ec);
    else copyFile(from, to, ec);
    if (ec) { err = ec.message(); fs::remove_all(to, ec); return false; }
    fs::remove_all(from, ec);
    if (ec) { err = "copied, but couldn't delete the original: " + ec.message(); return false; }
    return true;
}

static const char* steamAppId()
{
    if (g_edition == Edition::Enhanced) return "3240220";
    if (g_edition == Edition::Legacy) return "271590";
    return nullptr;
}

static void offerSteamVerify()
{
    const char* id = steamAppId();
    bool steam = contains(lower(u8(g_game)), "steamapps");
    line();
    line("  Mods that edited the game's own archives (with OpenIV) can't be undone by removing files.");
    line("  Steam's \"Verify integrity of game files\" fixes that, and puts back anything removed by mistake.");
    if (!steam || !id)
    {
        line("  Your copy isn't from Steam: use the Rockstar Games Launcher (Settings > your game > Verify");
        line("  Integrity) or Epic (Library > ... > Manage > Verify).");
        return;
    }
    if (askYes("  Ask Steam to verify GTA V now?"))
    {
        ShellExecuteW(nullptr, L"open", (L"steam://validate/" + toWide(id)).c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        good("Steam is verifying the game. Wait for it to finish before playing.");
    }
}

static void restoreClean()
{
    std::error_code ec;
    line();
    title("Restore GTA V to a clean, unmodded install");
    fs::path exeRel = g_exeDir.lexically_relative(g_game);
    if (!exeRel.empty() && *exeRel.begin() != L"..")
    {
        bad("SillyModInstaller.exe is inside the game folder. Move it (and \"Mods To Install\") somewhere else,");
        line("       e.g. Documents\\GTA Mods, run it from there and try again.");
        return;
    }
    if (gameIsRunning()) { bad("GTA V is running. Close the game first."); return; }
    line("  Looking at every file in " + u8(g_game) + " ...");
    std::vector<CleanItem> items = classifyGameFolder();
    std::vector<CleanItem*> remove, unsure;
    int game = 0;
    uint64_t bytes = 0;
    for (auto& it : items)
    {
        if (it.verdict == Verdict::Remove) { remove.push_back(&it); bytes += it.bytes; }
        else if (it.verdict == Verdict::Unsure) unsure.push_back(&it);
        else game++;
    }
    line();
    good(std::to_string(game) + " game files/folders will be kept.");
    if (!remove.empty())
    {
        line("     Not part of the game, will be removed (" + niceSize(bytes) + "):");
        for (auto* r : remove) line("       " + r->rel + "   - " + r->why);
    }
    if (!unsure.empty())
    {
        line("     Not sure about these (left alone unless you say so):");
        for (auto* u : unsure) line("       " + u->rel + "   - " + u->why);
    }
    if (remove.empty() && unsure.empty())
    {
        good("No extra files found: the folder already looks like a clean install.");
        offerSteamVerify();
        return;
    }
    if (!unsure.empty() && askYes("  Remove the \"not sure\" ones too? (Steam's verify puts back any that were the game's)", false))
        for (auto* u : unsure) remove.push_back(u);
    if (remove.empty()) { offerSteamVerify(); return; }

    line();
    line("  K = Keep a copy: move them to \"" + u8(removedRoot()) + "\"");
    line("      (recommended - option U puts them all back)");
    line("  D = Delete them for good");
    std::string a = lower(ask("  K, D, or Enter to cancel: "));
    bool del = a == "d";
    if (!del && a != "k") { line("  Cancelled. Nothing was changed."); return; }
    if (del && ask("  Type DELETE to confirm deleting " + std::to_string(remove.size()) + " item(s) for good: ") != "DELETE")
    {
        line("  Cancelled. Nothing was changed.");
        return;
    }
    fs::path dest = removedRoot() / P(timestamp());
    std::string list, err;
    int done = 0;
    for (auto* r : remove)
    {
        fs::path from = g_game / P(r->rel);
        bool ok;
        if (del) { fs::remove_all(from, ec); ok = !ec; err = ec ? ec.message() : ""; }
        else ok = moveItem(from, dest / P(r->rel), err);
        if (!ok) { bad("Couldn't remove " + r->rel + ": " + err); continue; }
        list += r->rel + "\n";
        done++;
    }
    if (!del && done) writeFile(dest / L"removed.txt", list.data(), list.size());
    good(std::to_string(done) + " of " + std::to_string(remove.size()) + " item(s) " + (del ? "deleted." : "moved to " + u8(dest)));
    offerSteamVerify();
}

static void undoRestore()
{
    std::error_code ec;
    std::vector<fs::path> runs;
    for (auto& e : fs::directory_iterator(removedRoot(), ec))
        if (fs::exists(e.path() / L"removed.txt", ec)) runs.push_back(e.path());
    std::sort(runs.rbegin(), runs.rend());
    line();
    if (runs.empty()) { line("No clean-ups to undo (only ones done with \"Keep a copy\" can be undone)."); return; }
    title("Which clean-up should be put back?");
    for (size_t i = 0; i < runs.size(); i++) line("  " + std::to_string(i + 1) + ". " + u8(runs[i].filename()));
    int k = atoi(ask("Number (Enter = cancel): ").c_str());
    if (k < 1 || k > (int)runs.size()) return;
    if (gameIsRunning()) { bad("GTA V is running. Close the game first."); return; }
    fs::path run = runs[k - 1];
    std::string text = readText(run / L"removed.txt"), left, err;
    int back = 0;
    for (size_t pos = 0; pos < text.size();)
    {
        size_t e = text.find('\n', pos);
        if (e == std::string::npos) e = text.size();
        std::string rel = trim(text.substr(pos, e - pos));
        pos = e + 1;
        if (rel.empty()) continue;
        if (fs::exists(g_game / P(rel), ec)) { bad(rel + " is already in the game folder; left the saved copy alone."); left += rel + "\n"; continue; }
        if (!moveItem(run / P(rel), g_game / P(rel), err)) { bad("Couldn't put back " + rel + ": " + err); left += rel + "\n"; continue; }
        back++;
    }
    if (left.empty()) { fs::remove(run / L"removed.txt", ec); removeEmptyParents(run); fs::remove(run, ec); }
    else writeFile(run / L"removed.txt", left.data(), left.size());
    good(std::to_string(back) + " item(s) put back in the game folder.");
}

static void getScriptHook()
{
    line();
    title("Script Hook V and ScriptHookVDotNet");
    line("  These two are what let mods run at all. They can't be shipped with this program, so:");
    line("  1. Your browser opens the download pages.");
    line(std::string("  2. Download Script Hook V (pick the ") + (g_edition == Edition::Legacy ? "normal/Legacy" : "GTA V ENHANCED") +
         " build) and, if a mod needs it, ScriptHookVDotNet.");
    line("  3. Save the .zip files into the \"Mods To Install\" folder (opening now too).");
    line("  4. Come back and choose option 1. The SDK and readme files are skipped automatically.");
    if (!askYes("Open the pages?")) return;
    ShellExecuteW(nullptr, L"open", L"http://www.dev-c.com/gtav/scripthookv/", nullptr, nullptr, SW_SHOWNORMAL);
    ShellExecuteW(nullptr, L"open", L"https://github.com/scripthookvdotnet/scripthookvdotnet/releases", nullptr, nullptr, SW_SHOWNORMAL);
    std::error_code ec;
    fs::create_directories(g_inbox, ec);
    ShellExecuteW(nullptr, L"open", g_inbox.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

static bool chooseGame(bool force)
{
    std::error_code ec;
    if (!force)
    {
        fs::path saved = savedGamePath();
        if (!saved.empty() && isGameDir(saved)) { g_game = saved; g_edition = editionOf(saved); return true; }
    }
    line("Looking for GTA V...");
    std::vector<GameFound> games = findGames();
    if (games.size() == 1 && !force)
    {
        g_game = games[0].dir;
    }
    else if (!games.empty())
    {
        title("Which copy of GTA V should I mod?");
        for (size_t i = 0; i < games.size(); i++)
            line("  " + std::to_string(i + 1) + ". GTA V " + editionName(games[i].edition) + " (" + games[i].where + "): " + u8(games[i].dir));
        line("  " + std::to_string(games.size() + 1) + ". Somewhere else (type or drag in the folder)");
        int k = atoi(ask("Number (Enter = 1): ").c_str());
        if (k == 0) k = 1;
        if (k >= 1 && k <= (int)games.size()) g_game = games[k - 1].dir;
        else games.clear();
    }
    if (games.empty())
    {
        if (!force) warn("I couldn't find GTA V automatically.");
        for (;;)
        {
            line("Drag your GTA V folder (the one with GTA5_Enhanced.exe or GTA5.exe) into this window,");
            line("or type its path, then press Enter. In Steam: right-click GTA V > Manage > Browse local files.");
            std::string a = unquote(ask("> "));
            if (a.empty()) return !g_game.empty();
            fs::path p = P(a);
            if (fs::is_regular_file(p, ec)) p = p.parent_path();
            if (isGameDir(p)) { g_game = p; break; }
            bad("That folder doesn't have GTA5_Enhanced.exe, GTA5.exe or PlayGTAV.exe in it.");
        }
    }
    g_edition = editionOf(g_game);
    saveSettings();
    return true;
}

static void status()
{
    line();
    title("=====================================================");
    title("  Silly Mod Installer  -  GTA V story-mode mods");
    title("=====================================================");
    line("  Game:   GTA V " + std::string(editionName(g_edition)) + "  " + u8(g_game));
    std::vector<Off> offs = loadOff();
    auto isOff = [&](const char* name) {
        for (auto& o : offs)
            if (lower(o.rel) == name) return true;
        return false;
    };
    if (allSwitchedOff()) warn("All mods are switched OFF (safe for GTA Online). Option F turns them back on.");
    else
    {
        if (hasSHV()) good("Script Hook V installed");
        else if (isOff("scripthookv.dll")) warn("Script Hook V is switched off, so no .asi mods load (option 5)");
        else warn("Script Hook V is missing: most mods need it (option G)");
        if (hasLoader()) good("ASI loader installed");
        else if (isOff("dinput8.dll")) warn("ASI loader (dinput8.dll) is switched off (option 5)");
        else warn("ASI loader (dinput8.dll) is missing: it comes with Script Hook V (option G)");
        if (hasSHVDN()) good("ScriptHookVDotNet installed");
        else if (isOff("scripthookvdotnet.asi")) warn("ScriptHookVDotNet is switched off, so no script mods load (option 5)");
        else line("  [ ]  ScriptHookVDotNet not installed (only needed for .cs/.dll script mods)");
    }
    int on = 0, offCount = 0;
    for (auto& m : scanMods()) (m.on ? on : offCount)++;
    line("  Mods in your game folder: " + std::to_string(on) + " on, " + std::to_string(offCount) + " off (option 5)");
    int waiting = 0;
    std::error_code ec;
    for (auto& e : fs::directory_iterator(g_inbox, ec))
    {
        std::string n = lower(u8(e.path().filename()));
        if (n != "installed" && n != "desktop.ini" && !n.empty() && n[0] != '.') waiting++;
    }
    line("  Mods To Install folder: " + std::to_string(waiting) + " item(s) waiting");
}

// ---------------------------------------------------------------------------------------------
int main()
{
    g_in = GetStdHandle(STD_INPUT_HANDLE);
    g_out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode;
    g_conIn = GetConsoleMode(g_in, &mode) != 0;
    g_conOut = GetConsoleMode(g_out, &mode) != 0;
    SetConsoleTitleW(L"Silly Mod Installer");

    wchar_t exe[MAX_PATH * 4];
    GetModuleFileNameW(nullptr, exe, (DWORD)(sizeof exe / sizeof exe[0]));
    g_exeDir = fs::path(exe).parent_path();
    g_inbox = g_exeDir / L"Mods To Install";
    std::error_code ec;
    fs::create_directories(g_inbox, ec);

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::vector<fs::path> dropped;
    for (int i = 1; i < argc; i++) dropped.push_back(argv[i]);

    try
    {
        if (!chooseGame(false) || g_game.empty())
        {
            bad("No game folder chosen, so there's nothing to do.");
            pause();
            return 1;
        }
        // Files dragged onto SillyModInstaller.exe: install them, then stop.
        if (!dropped.empty())
        {
            status();
            for (auto& d : dropped) installSource({d}, modName(d), true);
            pause();
            return 0;
        }
        for (;;)
        {
            status();
            line();
            line("  1  Install everything in \"Mods To Install\"");
            if (trainerEmbedded()) line("  2  Install / update the Silly Trainer (F6 vehicles, F7 characters)");
            line("  3  Show installed mods");
            line("  4  Remove (uninstall) a mod");
            line("  5  Find every mod in the game folder and switch them on/off one by one");
            line(allSwitchedOff() ? "  F  Switch all mods back ON" : "  F  Switch ALL mods OFF  (do this before playing GTA Online!)");
            line("  R  Restore the game to a clean install (removes every file that isn't the game's)");
            line("  U  Undo a clean-up (put the removed files back)");
            line("  G  Get Script Hook V / ScriptHookVDotNet");
            line("  O  Open the \"Mods To Install\" folder");
            line("  P  Pick a different game folder");
            line("  Q  Quit");
            std::string a = lower(ask("\nChoose: "));
            if (g_eof || a == "q" || a == "0") break;
            if (a == "1") installInbox();
            else if (a == "2" && trainerEmbedded()) installTrainer();
            else if (a == "3") showInstalled();
            else if (a == "4") uninstallMenu();
            else if (a == "5") { manageMods(); continue; }
            else if (a == "f") { if (allSwitchedOff()) switchOn(); else switchOff(); }
            else if (a == "r") restoreClean();
            else if (a == "u") undoRestore();
            else if (a == "g") getScriptHook();
            else if (a == "o") ShellExecuteW(nullptr, L"open", g_inbox.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            else if (a == "p") chooseGame(true);
            else continue;
            pause();
        }
    }
    catch (std::exception& e)
    {
        bad(std::string("Something went wrong: ") + e.what());
        pause();
        return 1;
    }
    fs::remove_all(workDir(), ec);
    return 0;
}
