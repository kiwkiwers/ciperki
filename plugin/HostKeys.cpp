#if defined (_WIN32)
 #define WIN32_LEAN_AND_MEAN
 #define NOMINMAX
 #include <windows.h>
 #include <ole2.h>
 #include <shlobj.h>
 #include <shobjidl.h>
 #pragma comment (lib, "shell32.lib")
 #pragma comment (lib, "ole32.lib")
 #pragma comment (lib, "uuid.lib")
#endif

#include "Editor.h"

// JUCE runs file drags on a thread of its own. That thread never saw the mouse button go down, because the press happened
// in the web view, so Windows ends the drag at once. The window's own thread shares its input with the web view inside it,
// so the drag is run from here instead.
bool dragFileOut (const juce::File& file)
{
   #if defined (_WIN32)
    const bool ole = SUCCEEDED (OleInitialize (nullptr)); bool dropped = false; IShellItem* item = nullptr; IDataObject* data = nullptr;

    if (SUCCEEDED (SHCreateItemFromParsingName (file.getFullPathName().toWideCharPointer(), nullptr, IID_PPV_ARGS (&item))) && SUCCEEDED (item->BindToHandler (nullptr, BHID_DataObject, IID_PPV_ARGS (&data))))
    {
        const auto log = juce::SystemStats::getEnvironmentVariable ("CIPERKI_DRAG_LOG", {}); GUITHREADINFO g {}; g.cbSize = sizeof g; GetGUIThreadInfo (0, &g); char cls[80] {}; if (g.hwndCapture) GetClassNameA (g.hwndCapture, cls, 80); juce::String before ("DRAG button "); before << (GetKeyState (VK_LBUTTON) < 0 ? "down" : "up") << (GetAsyncKeyState (VK_LBUTTON) < 0 ? " really down" : " really up") << ", captured by " << cls; const auto t0 = juce::Time::getMillisecondCounter();
        ReleaseCapture(); DWORD effect = DROPEFFECT_NONE; const HRESULT hr = SHDoDragDrop (nullptr, data, nullptr, DROPEFFECT_COPY, &effect); dropped = hr == DRAGDROP_S_DROP && effect != DROPEFFECT_NONE;
        before << ", result " << juce::String::toHexString ((int) hr) << ", effect " << (int) effect << " after " << (int) (juce::Time::getMillisecondCounter() - t0) << " ms"; if (log.isNotEmpty()) juce::File (log).appendText (before + juce::newLine.getDefault());
    }

    if (data != nullptr) data->Release(); if (item != nullptr) item->Release(); if (ole) OleUninitialize(); return dropped;
   #else
    return juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false);
   #endif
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
