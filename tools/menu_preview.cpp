// Draws the in-game menu's panel into an image, with the settings file the mod comes with, to see
// its layout without the game: menu_preview <settings.ini> <out.bmp> [tab] [row] [scale%]
#include "../src/menu.cpp"

#include <cstdio>
#include <cstdlib>

int wmain(int argc, wchar_t** argv)
{
    if (argc < 3) {
        std::fwprintf(stderr, L"menu_preview <settings.ini> <out.bmp> [tab] [row] [scale%%]\n");
        return 2;
    }
    using namespace nrp::menu;
    g_path = argv[1];
    reload();
    g_tab = argc > 3 ? _wtoi(argv[3]) : 0;
    g_row = argc > 4 ? _wtoi(argv[4]) : 0;
    const int scale = argc > 5 ? _wtoi(argv[5]) : 100;
    g_open = true;
    preview("Jason \xC2\xB7 Driving Vapid '70 Ganado at 54 mph \xC2\xB7 \xF0\x9F\x93\x8D Downtown, Vice City \xC2\xB7 \xF0\x9F\x93\xBB Flash FM",
            "\xF0\x9F\x9A\xA8 \xE2\x98\x85\xE2\x98\x85\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86\xE2\x98\x86 \xC2\xB7 \xF0\x9F\x95\x96 7:05 pm \xC2\xB7 \xE2\x98\x80\xEF\xB8\x8F Clear 70\xC2\xB0" "F",
            "larp-more-better 0.8.1 \xC2\xB7 3840\xC3\x97" "2160 \xC2\xB7 High End PC \xC2\xB7 DLSS RR Balanced \xC2\xB7 DLSS FG 2x \xC2\xB7 60 fps");
    const RECT all{0, 0, MulDiv(kWidth, scale, 100), MulDiv(panel_height(), scale, 100)};
    const HDC screen = GetDC(nullptr);
    const HDC dc = CreateCompatibleDC(screen);
    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof info.bmiHeader;
    info.bmiHeader.biWidth = all.right;
    info.bmiHeader.biHeight = -all.bottom;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    void* bits = nullptr;
    const HBITMAP bitmap = CreateDIBSection(screen, &info, DIB_RGB_COLORS, &bits, nullptr, 0);
    SelectObject(dc, bitmap);
    draw(dc, all);
    GdiFlush();
    FILE* out = _wfopen(argv[2], L"wb");
    if (!out)
        return 1;
    const DWORD size = static_cast<DWORD>(all.right * all.bottom * 4);
    BITMAPFILEHEADER file{0x4D42, static_cast<DWORD>(sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + size), 0, 0,
                          sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER)};
    std::fwrite(&file, sizeof file, 1, out);
    std::fwrite(&info.bmiHeader, sizeof info.bmiHeader, 1, out);
    std::fwrite(bits, size, 1, out);
    std::fclose(out);
    return 0;
}
