// SPDX-License-Identifier: GPL-3.0-or-later
// Include in the battle check body with game/ares_ui.h in scope.
{
    char name[80]{};
    sprintf_s(name, "yr-b2-picture-%lu-%llu.pcx", GetCurrentProcessId(), GetTickCount64());
    // Two one-pixel rows. Row 1 is magenta with nonzero plane padding,
    // row 2 is a single run spanning all three planes.
    unsigned char data[128 + 10]{};
    data[0]=10; data[1]=5; data[2]=1; data[3]=8;
    data[10]=1; data[65]=3; data[66]=2;
    data[128]=0xc1; data[129]=255; data[130]=8;
    data[131]=0; data[132]=9;
    data[133]=0xc1; data[134]=255; data[135]=10;
    data[136]=0xc6; data[137]=80;
    auto readPage = [&](DWORD bytes) {
        HANDLE out = CreateFileA(name, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (out == INVALID_HANDLE_VALUE) return false;
        DWORD written = 0;
        const bool ok = WriteFile(out, data, bytes, &written, nullptr) && written == bytes;
        CloseHandle(out);
        return ok;
    };
    CHECK(readPage(sizeof data));
    std::unique_ptr<Surface> page(AresUI::LoadPagePicture(name));
    auto* cached = AresUI::Picture(name);
    CHECK(DeleteFileA(name));
    CHECK(page && page->Get_Width()==1 && page->Get_Height()==2);
    CHECK(page->Get_Pixel(Point2D(0,0))==DSurface::Build_Hicolor_Pixel(255,0,255));
    CHECK(cached && cached==AresUI::Picture(name) &&
        cached->Get_Pixel(Point2D(0,1))==DSurface::Build_Hicolor_Pixel(80,80,80));
    CHECK(readPage(sizeof data - 1));
    CHECK(!AresUI::LoadPagePicture(name));
    CHECK(DeleteFileA(name));
    data[136]=0xc7;
    CHECK(readPage(sizeof data));
    CHECK(!AresUI::LoadPagePicture(name));
    CHECK(DeleteFileA(name));
    data[136]=0xc0;
    CHECK(readPage(sizeof data));
    CHECK(!AresUI::LoadPagePicture(name));
    CHECK(DeleteFileA(name));
}
