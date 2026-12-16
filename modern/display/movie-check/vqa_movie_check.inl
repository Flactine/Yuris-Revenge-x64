// SPDX-License-Identifier: GPL-3.0-or-later
// Included with the hidden-window game fixture to exercise the real
// VQA loader, callbacks, decoder, presentation and software fallback.
using Bytes = std::vector<unsigned char>;

void Chunk(Bytes& dest, const char (&tag)[5], const Bytes& payload)
{
    dest.insert(dest.end(), tag, tag + 4);
    for (int shift = 24; shift >= 0; shift -= 8) dest.push_back(static_cast<unsigned char>(payload.size() >> shift));
    dest.insert(dest.end(), payload.begin(), payload.end());
    if (payload.size() & 1) dest.push_back(0);
}

void Make_Vqa(const char* path, int mode, bool transparent = false)
{
    VQAHeader header{};
    header.Version = VQAHD_VER2;
    if (transparent) header.Flags |= VQAHDF_TRANS;
    header.ColorMode = static_cast<unsigned char>(mode);
    header.Frames = header.Groupsize = 3;
    header.FPS = 15;
    header.ImageWidth = 8;
    header.ImageHeight = header.BlockWidth = header.BlockHeight = 4;
    header.CBentries = 1;
    header.SampleRate = 22050;
    header.Channels = 1;
    header.BitsPerSample = 8;
    const auto* raw = reinterpret_cast<const unsigned char*>(&header);
    Bytes body{'W', 'V', 'Q', 'A'};
    Chunk(body, "VQHD", Bytes(raw, raw + sizeof header));
    const auto index = body.size() + 8;
    Chunk(body, "FINF", Bytes(12));
    for (int frame = 0; frame < 3; ++frame) {
        unsigned offset = unsigned((8 + body.size()) / 2);
        if (!mode && frame != 2) offset |= VQAFINF_PAL;
        std::memcpy(body.data() + index + frame * 4, &offset, 4);
        Bytes video;
        if (!mode && frame != 2) {
            Bytes palette(frame ? 6 : 768);
            if (!frame) palette[254 * 3] = 63;
            palette[0] = 63;
            palette[frame ? 5 : 4] = 63;
            Chunk(video, "CPL0", palette);
        }
        if (!frame) {
            Bytes book;
            for (int i = 0; i < 16; ++i) {
                if (!mode) book.push_back(transparent ? 0 : 254);
                else book.insert(book.end(), {0, 0x7c});
            }
            Chunk(video, "CBF0", book);
        }
        if (mode == 4) Chunk(video, "VPT0", frame ? Bytes{0, 0x40, 0, 0x40} : Bytes{0, 0, 0, 0});
        else if (mode == 1) Chunk(video, "VPT0", frame ? Bytes{0, 31, 0, 0x80} : Bytes{0, 0xe0, 0, 0x83});
        else Chunk(video, "VPT0", frame == 2 ? Bytes{1, 254, 255, 255} : Bytes{0, 1, 0, 255});
        Chunk(body, "VQFR", video);
    }
    Bytes file;
    Chunk(file, "FORM", body);
    FILE* output = nullptr;
    Check(!fopen_s(&output, path, "wbx") && output, "exclusive fixture file");
    Check(fwrite(file.data(), 1, file.size(), output) == file.size() && !fclose(output), "write VQA");
}

unsigned radarCues;
void __fastcall Radar_Cue(void* data)
{
    Check(data && static_cast<SubTitle*>(data)->Get_Display_Time() == 0, "VQA radar cue");
    ++radarCues;
}

void Check_Vqa_Radar(const char* path, Dx11Driver driver)
{
    auto sidebar = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(168, Logical.cy));
    Check(sidebar && sidebar->Fill(Base) && VisibleSurface->Fill(Base), "VQA sidebar clear");
    SidebarSurface = sidebar.get();
    Begin_Radar_Movie(true);
    const auto publish = [&] {
        Check(sidebar->Fill_Rect(Rect(22, 51, 2, 1), Caption), "VQA radar tooltip");
        Cover_Radar_Movie(22, 51, 2, 1);
        Check(Blit_Sidebar_Hud(*VisibleSurface, Rect(696, 48, 168, 110), *sidebar, Rect(0, 48, 168, 110)),
            "VQA sidebar blit");
        Copy_Radar_Movie(0, 48, 168, 110, 696, 0);
        Compare_Pixels({1193, 661}, 0, false, [](POINT p) -> unsigned {
            const int x = p.x - 716, y = p.y - 50;
            if (x < 0 || x >= 8 || y < 0 || y >= 4) return Base;
            if (x >= 2 && x < 4 && y == 1) return Caption;
            return x < 4 ? 0xf800 : 0x07e0;
        });
    };
    auto movie = std::unique_ptr<VQHandle>(Movie_Create(path, SidebarSurface, Rect(0, 0, 0, 0),
        sidebar->Get_Rect(), 0, false));
    Check(movie && movie->VQA->Has_Movie_Buffer() && movie->Subtitles, "radar VQA open");
    {
        VQMovieHandle player(movie.release());
        player.SetPosition(20, 50);
        auto& subs = *player.Player->Subtitles;
        subs.mSubTitles = new DynamicVectorClass<SubTitle*>;
        auto* cue = new SubTitle;
        cue->Set_Display_Time(0);
        cue->Set_Display_Duration(100);
        subs.mSubTitles->Add(cue);
        radarCues = 0;
        player.InitSubtitles(Radar_Cue);
        Check(player.AdvanceFrame() && display.radar.vqa == player.Player && !display.radar.visible
            && sidebar->Get_Pixel({20, 50}) == Base, "VQA radar native plane");
        player.Pause(true);
        publish();
        Release_Presentation_Resources(display);
        Release_Presentation_Resources(display);
        Check(display.radar.restore && display.radar.vqa == player.Player, "retain paused radar after retries");
        Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "replace VQA radar device");
        publish();
        Check(radarCues == 1, "device recovery did not replay subtitle notification");
    }
    Check(!display.radar.vqa, "VQA radar owner released");
    display.radar.Release_Device();
    Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "closed VQA radar device");
    publish();
    Begin_Radar_Movie(false);
    SidebarSurface = nullptr;
}

bool sawVqa;

void CALLBACK Inspect_Vqa(HWND window, UINT, UINT_PTR timer, DWORD)
{
    if (!display.fullscreen.active) return;
    KillTimer(window, timer);
    Check(CurrentVQ && display.fullscreen.vqa == CurrentVQ && !display.fullscreen.owner,
        "blocking VQA owns movie layer");
    Check(Present_Game_Frame(&display, MainWindow, Logical, Read_Window_Frame).cx == Logical.cx &&
        display.fullscreen.traced, "blocking VQA presents");
    sawVqa = true;
}

void Check_Vqa_Playback(Dx11Driver driver)
{
    Set_Option(OPTION_NO_AUDIO);
    Clear_Option(OPTION_SIMPLE_TIMER_CALLBACK);
    Clear_Option(OPTION_NO_BUFFER);
    Clear_Option(OPTION_PLAY_FROM_MIXFILE);
    auto hidden = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(8, 4));
    auto alternate = std::unique_ptr<DSurface>(DSurface::Create_Memory_Surface(Logical.cx, Logical.cy));
    Check(hidden && alternate && alternate->Fill(0x4321), "VQA surfaces");
    HiddenSurface = hidden.get();
    AlternateSurface = alternate.get();
    for (const int sample : {0, 1, 4, 5}) {
        const bool transparent = sample == 5;
        const int mode = transparent ? 0 : sample;
        char path[80];
        std::snprintf(path, sizeof path, "fixture_%lu_%d.vqa", GetCurrentProcessId(), mode);
        Make_Vqa(path, mode, transparent);
        const Rect dest(19, -7, 793, 489);
        auto movie = std::unique_ptr<VQHandle>(Movie_Create(path, AlternateSurface, Rect(0, 0, 0, 0), dest, 0, true));
        Check(movie && movie->VQA->Has_Movie_Buffer() && movie->Subtitles, "open buffered VQA");
        movie->StretchRect = dest;
        auto& subs = *movie->Subtitles;
        subs.mSubTitles = new DynamicVectorClass<SubTitle*>;
        subs.SubSurface = DSurface::Create_Memory_Surface(4, 2);
        subs.CaptionRect = Rect(0, 0, 4, 2);
        Check(subs.SubSurface && subs.SubSurface->Fill(0) &&
            subs.SubSurface->Fill_Rect(Rect(1, 1, 2, 1), 0xffff), "VQA caption");
        Check(VisibleSurface->Fill(Base) && hidden->Fill(0x1234), "VQA clear");
        Register_Vqa_Movie(movie.get());
        for (int frame = 0; frame < 3; ++frame) {
            const bool holdPrimary = mode == 0 && frame == 1;
            if (holdPrimary) Check(VisibleSurface->Lock() != nullptr, "hold primary during palette change");
            bool finished = false;
            const auto start = GetTickCount64();
            while (!Movie_Advance_Frame(movie.get(), finished)) {
                Check(!finished && GetTickCount64() - start < 3000, "advance VQA");
                Sleep(1);
            }
            if (holdPrimary) Check(VisibleSurface->Unlock(), "release primary after palette change");
            Check(display.fullscreen.active && display.fullscreen.vqa == movie.get() &&
                hidden->Get_Pixel({0, 0}) == 0x1234 && alternate->Get_Pixel({0, 0}) == 0x4321,
                "VQA decoder bypasses CPU targets");
            const auto expected = [&](POINT p) -> unsigned {
                const auto x = p.x - dest.X, y = p.y - dest.Y;
                if (x < 0 || y < 0 || x >= dest.Width || y >= dest.Height) return Base;
                const int u = x * 8 / dest.Width, v = y * 4 / dest.Height;
                if (subs.CaptionRect.Is_Valid() && v == 3 && (u == 3 || u == 4)) return 0xffff;
                if (mode == 4) return 0xf800;
                if (mode == 1) return u < 4 ? 0xf800 : frame ? 31 : 0x07c0;
                if (transparent && frame < 2 && u < 4) return Base;
                return ((u < 4) != (frame == 2)) ? 0xf800 : frame ? 31 : 0x07e0;
            };
            Compare_Pixels(Logical, Base, true, expected);
            if (frame == 1) {
                Movie_Pause(movie.get());
                CurrentVQ = movie.get();
                Movie_Update_Visible_Surface();
                CurrentVQ = nullptr;
                Release_Presentation_Resources(display);
                Release_Presentation_Resources(display);
                Check(display.fullscreen.restore && display.fullscreen.vqa == movie.get(),
                    "retain paused VQA after retries");
                Check(SUCCEEDED(display.presenter.Initialize(MainWindow, driver)), "VQA restore device");
                Compare_Pixels({1193, 661}, Base, true, expected);
                Movie_Resume(movie.get());
            }
            if (frame == 2 || (transparent && frame == 1)) {
                display.fullscreen.enabled = false;
                Check(Repaint_Vqa_Frame(movie.get()) && !display.fullscreen.active, "VQA fallback");
                Compare_Pixels(Logical, Base, false, expected);
                if (transparent && frame == 1) {
                    subs.CaptionRect = Rect(0, 0, 0, 0);
                    Check(Repaint_Vqa_Frame(movie.get()), "second keyed fallback with expired caption");
                    Compare_Pixels(Logical, Base, false, expected);
                }
                display.fullscreen.enabled = true;
                if (transparent) {
                    Check(Repaint_Vqa_Frame(movie.get()) && display.fullscreen.active, "resume keyed GPU");
                    Compare_Pixels(Logical, Base, true, expected);
                }
            }
        }
        Movie_Destroy(movie.get());
        Check(!display.fullscreen.vqa, "close VQA");
        if (!mode && !transparent) {
            Check_Vqa_Radar(path, driver);
            auto blocking = std::unique_ptr<VQHandle>(Movie_Create(path, AlternateSurface,
                Rect(0, 0, 0, 0), dest, 0, true));
            sawVqa = false;
            Check(blocking && SetTimer(MainWindow, 2, 10, Inspect_Vqa), "blocking VQA setup");
            Movie_Play(blocking.get(), false, THEME_NONE, false);
            KillTimer(MainWindow, 2);
            Check(sawVqa && !CurrentVQ && !display.fullscreen.vqa, "blocking VQA releases owner");
        }
        Check(DeleteFileA(path), "release VQA file");
    }
    AlternateSurface = HiddenSurface = nullptr;
    std::printf("PASS VQA: CPL prefix, RGB555, delta retention, subtitle, resize, pause, recovery and fallback.\n");
}
