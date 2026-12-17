// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <objidl.h>

namespace NativeSave {
// Optional CnCNet OLE metadata, independent of the versioned scenario stream.
struct ClientSave {
    int mission = 0;
    int speed = -1;

    static bool ReadNumber(IStorage* storage, const wchar_t* key, int& value)
    {
        IStream* stream = nullptr;
        const HRESULT hr = storage->OpenStream(key, nullptr, STGM_READ | STGM_SHARE_EXCLUSIVE, 0, &stream);
        if (hr == STG_E_FILENOTFOUND) return true;
        if (FAILED(hr)) return false;
        STATSTG stat{};
        ULONG bytes = 0;
        int number = 0;
        const bool ok = SUCCEEDED(stream->Stat(&stat, STATFLAG_NONAME)) &&
            stat.cbSize.QuadPart == sizeof number &&
            SUCCEEDED(stream->Read(&number, sizeof number, &bytes)) && bytes == sizeof number;
        stream->Release();
        if (ok) value = number;
        return ok;
    }

    static bool WriteNumber(IStorage* storage, const wchar_t* key, int value)
    {
        IStream* stream = nullptr;
        if (FAILED(storage->CreateStream(key, STGM_CREATE | STGM_WRITE | STGM_SHARE_EXCLUSIVE,
            0, 0, &stream))) return false;
        ULONG bytes = 0;
        const HRESULT hr = stream->Write(&value, sizeof value, &bytes);
        stream->Release();
        return SUCCEEDED(hr) && bytes == sizeof value;
    }

    bool Write(IStorage* storage) const
    {
        return (!mission || WriteNumber(storage, L"CustomMissionID", mission)) &&
            unsigned(speed) <= 6 && WriteNumber(storage, L"GameSpeed", speed);
    }

    bool Read(IStorage* storage, bool campaign)
    {
        mission = 0;
        speed = -1;
        if (campaign && !ReadNumber(storage, L"CustomMissionID", mission)) return false;
        if (!ReadNumber(storage, L"GameSpeed", speed) || unsigned(speed) > 6) speed = -1;
        return true;
    }
};

bool LoadLocal(const char* path, ClientSave& values);
}
