#pragma once

#include <filesystem>
#include <string>
#include <vector>
#include <windows.h>

struct SmartLibraryItem
{
    std::wstring name, sequence;
};

std::vector<SmartLibraryItem> read_smart_library ( const std::filesystem::path& mapping );

void show_smart_actions ( HWND owner, const std::filesystem::path& directory );
