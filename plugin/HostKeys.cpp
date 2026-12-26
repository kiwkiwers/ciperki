#if defined (_WIN32)
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
#endif

#include "Editor.h"

void dragFilesOut (const juce::StringArray& files)
{
   #if defined (_WIN32)
    ReleaseCapture();
   #endif
    juce::DragAndDropContainer::performExternalDragDropOfFiles (files, false);
}

void passSpaceToHost (void* windowHandle)
{
   #if defined (_WIN32)
    const auto child = static_cast<HWND> (windowHandle); if (child == nullptr) return;
    HWND host = GetAncestor (child, GA_ROOTOWNER); if (host == nullptr || host == child) return;
    SetFocus (host); const auto scan = static_cast<LPARAM> (MapVirtualKeyW (VK_SPACE, MAPVK_VK_TO_VSC)) << 16;
    PostMessageW (host, WM_KEYDOWN, VK_SPACE, scan | 1); PostMessageW (host, WM_KEYUP, VK_SPACE, scan | 1 | (LPARAM) 0xC0000000);
   #else
    (void) windowHandle;
   #endif
}
