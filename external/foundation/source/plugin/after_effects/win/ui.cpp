#include "../ui.h"

#include <stdint.h>
#include <vector>
#include <array>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cmath>


#include <Windows.h>

#include "codec_registration.hpp"

// dialog comtrols
enum : int32_t {
	OUT_noUI = -1,
	OUT_OK = IDOK,
	OUT_Cancel = IDCANCEL,
    OUT_SubTypes_Menu = 3,
    OUT_SubTypes_Label = 4,
    OUT_Quality_Menu = 5,
    OUT_Quality_Label = 6,
    OUT_ChunkCount_Menu = 7,
    OUT_ChunkCount_Label = 8,
    OUT_Noise_Menu = 9,          // PixelPress 1.3.1: 0-5 %
    OUT_Noise_Label = 10,
    OUT_Gpu_Menu = 11,           // PixelPress 1.7.0: Off / On
    OUT_Gpu_Label = 12,
    OUT_GpuHapR_Menu = 13,       // PixelPress 1.7.0: Hap R on the GPU: Fast / Best
    OUT_GpuHapR_Label = 14
};


// globals
HINSTANCE hDllInstance = NULL;

static WORD	g_item_clicked = 0;

static LRESULT g_SubType = 0;
static LRESULT g_Quality = 0;
static LRESULT g_ChunkCount = 0;
static float g_Noise = 0.f;
static int g_Gpu = 0, g_GpuHapR = 0;

static void fillMenu(HWND hwndDlg, int id, const char* const* labels, int count, int current)
{
    HWND menu = GetDlgItem(hwndDlg, id);
    for (int n = 0; n < count; ++n) {
        LRESULT i = SendMessageA(menu, CB_ADDSTRING, 0, (LPARAM)labels[n]);
        SendMessage(menu, CB_SETITEMDATA, (WPARAM)i, (LPARAM)n);
        if (n == current)
            SendMessage(menu, CB_SETCURSEL, (WPARAM)i, 0);
    }
}

static int readMenu(HWND hwndDlg, int id, int fallback)
{
    HWND menu = GetDlgItem(hwndDlg, id);
    LRESULT cur_sel = SendMessage(menu, (UINT)CB_GETCURSEL, 0, 0);
    return cur_sel == CB_ERR ? fallback : (int)SendMessage(menu, (UINT)CB_GETITEMDATA, (WPARAM)cur_sel, 0);
}

static BOOL CALLBACK DialogProc(HWND hwndDlg, UINT message, WPARAM wParam, LPARAM lParam) 
{
    switch (message) 
    { 
		case WM_INITDIALOG:
			do{
                const auto& codec = *CodecRegistry::codec();
                {
                    HWND menu = GetDlgItem(hwndDlg, OUT_SubTypes_Menu);
                    bool hasSubTypes(codec.details().subtypes.size() > 0);
                    if (hasSubTypes) {
                        // set up the menu
                        auto subTypes = codec.details().subtypes;
                        auto subType = subTypes.begin();

                        for (int i = 0; i < subTypes.size(); ++i, ++subType)
                        {
                            SendMessage(menu, (UINT)CB_ADDSTRING, (WPARAM)wParam, (LPARAM)(LPCTSTR)subType->second.c_str());
                            DWORD subTypeVal = reinterpret_cast<DWORD&>(subType->first);
                            SendMessage(menu, (UINT)CB_SETITEMDATA, (WPARAM)i, (LPARAM)subTypeVal); // subtype fourcc

                            if (subTypeVal == g_SubType)
                                SendMessage(menu, CB_SETCURSEL, (WPARAM)i, (LPARAM)0);
                        }
                    }
                    else
                    {
                        // do not show subtypes item or label
                        ShowWindow(menu, SW_HIDE);
                        HWND label = GetDlgItem(hwndDlg, OUT_SubTypes_Label);
                        ShowWindow(label, SW_HIDE);
                    }
                }

                {
                    HWND menu = GetDlgItem(hwndDlg, OUT_Quality_Menu);
                    if (codec.details().quality.hasQualityForAnySubType)
                    {
                        // set up the menu
                        auto qualities = codec.details().quality.descriptions;
                        auto quality = qualities.begin();

                        for (int i = 0; i < qualities.size(); ++i, ++quality)
                        {
                            SendMessage(menu, (UINT)CB_ADDSTRING, (WPARAM)wParam, (LPARAM)(LPCTSTR)quality->second.c_str());
                            SendMessage(menu, (UINT)CB_SETITEMDATA, (WPARAM)i, (LPARAM)(DWORD)quality->first); // this is the quality enum

                            if (quality->first == g_Quality)
                                SendMessage(menu, CB_SETCURSEL, (WPARAM)i, (LPARAM)0);
                        }

                        // enable / disable depending upon selected codec subtype
                        auto enabledForSelectedCodecSubtype = codec.details().hasQualityForSubType(reinterpret_cast<Codec4CC&>(g_SubType));
                        EnableWindow( menu, enabledForSelectedCodecSubtype ? TRUE : FALSE );
                    }
                    else
                    {
                        // do not show qualities item
                        ShowWindow(menu, SW_HIDE);
                    }
                }

                {
                    HWND menu = GetDlgItem(hwndDlg, OUT_ChunkCount_Menu);
                    if (codec.details().hasChunkCount)
                    {
                        // set up the menu
                        auto descriptions = std::array<std::pair<int, std::string>, 15>{
                            { {0, "Auto (8)"}, {1, "1"}, {2, "2"}, { 3, "3"}, { 4, "4"},
                            { 5, "5"}, { 6, "6"}, { 7, "7" }, { 8, "8" },
                            { 12, "12" }, { 16, "16" }, { 24, "24" }, { 32, "32" }, { 48, "48" }, { 64, "64" }
                        } };
                        auto description = descriptions.begin();

                        for (int i = 0; i < descriptions.size(); ++i, ++description)
                        {
                            SendMessage(menu, (UINT)CB_ADDSTRING, (WPARAM)wParam, (LPARAM)(LPCTSTR)description->second.c_str());
                            SendMessage(menu, (UINT)CB_SETITEMDATA, (WPARAM)i, (LPARAM)(DWORD)description->first);

                            if (description->first == g_ChunkCount) {
                                SendMessage(menu, CB_SETCURSEL, (WPARAM)i, (LPARAM)0);
                            }
                        }
                        // a count typed in on the Mac (e.g. 10) that isn't in the list: add it
                        if (SendMessage(menu, CB_GETCURSEL, 0, 0) == CB_ERR) {
                            auto custom = std::to_string(g_ChunkCount);
                            LRESULT i = SendMessage(menu, (UINT)CB_ADDSTRING, 0, (LPARAM)(LPCTSTR)custom.c_str());
                            SendMessage(menu, (UINT)CB_SETITEMDATA, (WPARAM)i, (LPARAM)(DWORD)g_ChunkCount);
                            SendMessage(menu, CB_SETCURSEL, (WPARAM)i, (LPARAM)0);
                        }
                    }
                    else
                    {
                        // do not show qualities item
                        ShowWindow(menu, SW_HIDE);
                        HWND label = GetDlgItem(hwndDlg, OUT_ChunkCount_Label);
                        ShowWindow(label, SW_HIDE);
                    }
                }
                {   // 1.3.1: anti-banding noise, 0-5 %
                    HWND menu = GetDlgItem(hwndDlg, OUT_Noise_Menu);
                    const int cur = (int)std::lround(g_Noise);
                    const char* label[] = { "0% (off)", "1%", "2%", "3%", "4%", "5%" };
                    for (int n = 0; n <= (int)kUiNoiseMax; ++n) {
                        LRESULT i = SendMessageA(menu, CB_ADDSTRING, 0, (LPARAM)label[n]);
                        SendMessage(menu, CB_SETITEMDATA, (WPARAM)i, (LPARAM)n);
                        if (n == cur)
                            SendMessage(menu, CB_SETCURSEL, (WPARAM)i, 0);
                    }
                }
                {   // 1.7.0: GPU encoding
                    static const char* const gpu[] = { "Off", "On" };
                    static const char* const hapr[] = { "Fast", "Best" };
                    fillMenu(hwndDlg, OUT_Gpu_Menu, gpu, 2, g_Gpu);
                    fillMenu(hwndDlg, OUT_GpuHapR_Menu, hapr, 2, g_GpuHapR);
                    EnableWindow(GetDlgItem(hwndDlg, OUT_GpuHapR_Menu), g_Gpu ? TRUE : FALSE);
                }
            } while(0);


			return TRUE;
 

        case WM_COMMAND: 
			g_item_clicked = LOWORD(wParam);
            if (LOWORD(wParam) == OUT_Gpu_Menu && HIWORD(wParam) == CBN_SELCHANGE) {   // 1.7.0
                EnableWindow(GetDlgItem(hwndDlg, OUT_GpuHapR_Menu), readMenu(hwndDlg, OUT_Gpu_Menu, 0) ? TRUE : FALSE);
                return TRUE;
            }

            switch (LOWORD(wParam)) 
            { 
                case OUT_OK: 
				case OUT_Cancel:  // do the same thing, but g_item_clicked will be different
					do{
                        // subType
                        const auto& codec = *CodecRegistry::codec();

                        bool hasSubTypes(codec.details().subtypes.size() > 0);
                        if (hasSubTypes) {
                            HWND menu = GetDlgItem(hwndDlg, OUT_SubTypes_Menu);

                            LRESULT cur_sel = SendMessage(menu, (UINT)CB_GETCURSEL, (WPARAM)0, (LPARAM)0);
                            g_SubType = SendMessage(menu, (UINT)CB_GETITEMDATA, (WPARAM)cur_sel, (LPARAM)0);
                        }

                        // quality
                        if (codec.details().quality.hasQualityForAnySubType)
                        {
                            HWND menu = GetDlgItem(hwndDlg, OUT_Quality_Menu);

                            // get the channel index associated with the selected menu item
                            LRESULT cur_sel = SendMessage(menu, (UINT)CB_GETCURSEL, (WPARAM)0, (LPARAM)0);
                            g_Quality = SendMessage(menu, (UINT)CB_GETITEMDATA, (WPARAM)cur_sel, (LPARAM)0);
                        }

                        // chunk count
                        if (codec.details().hasChunkCount)
                        {
                            HWND menu = GetDlgItem(hwndDlg, OUT_ChunkCount_Menu);

                            LRESULT cur_sel = SendMessage(menu, (UINT)CB_GETCURSEL, (WPARAM)0, (LPARAM)0);
                            if (cur_sel != CB_ERR)
                                g_ChunkCount = (int)SendMessage(menu, (UINT)CB_GETITEMDATA, (WPARAM)cur_sel, (LPARAM)0);
                        }

                        // 1.3.1: noise percentage from the dropdown
                        {
                            HWND menu = GetDlgItem(hwndDlg, OUT_Noise_Menu);
                            LRESULT cur_sel = SendMessage(menu, (UINT)CB_GETCURSEL, 0, 0);
                            if (cur_sel != CB_ERR)
                                g_Noise = (float)SendMessage(menu, (UINT)CB_GETITEMDATA, (WPARAM)cur_sel, 0);
                        }
                        g_Gpu = readMenu(hwndDlg, OUT_Gpu_Menu, g_Gpu);              // 1.7.0
                        g_GpuHapR = readMenu(hwndDlg, OUT_GpuHapR_Menu, g_GpuHapR);
					}while(0);

					//PostMessage((HWND)hwndDlg, WM_QUIT, (WPARAM)WA_ACTIVE, lParam);
					EndDialog(hwndDlg, 0);
                    //DestroyWindow(hwndDlg); 
                    return TRUE;
            } 
    } 
    return FALSE; 
} 

bool
ui_OutDialog(Codec4CC& subType, int& quality, int &chunkCount, float& noise, int& gpu, int& gpuHapR, void *platformSpecific)
{
    g_Gpu = gpu;
    g_GpuHapR = gpuHapR;
	// set globals
    g_SubType = reinterpret_cast<DWORD&>(subType);
	g_Quality = quality;
    g_ChunkCount = chunkCount;
    g_Noise = noise;

    // do dialog
    HWND* hwndOwner = (HWND *)platformSpecific;
    DialogBox(hDllInstance, (LPSTR)"OUTDIALOG", *hwndOwner, (DLGPROC)DialogProc);

	if(g_item_clicked == OUT_OK)
	{
        const auto& codec = *CodecRegistry::codec();

        bool hasSubTypes = (codec.details().subtypes.size() > 0);
        if (hasSubTypes)
            subType = reinterpret_cast<Codec4CC&>(g_SubType);

        if (codec.details().quality.hasQualityForAnySubType)
            quality = (int)g_Quality;
		
        if (codec.details().hasChunkCount)
            chunkCount = (int)g_ChunkCount;
        noise = g_Noise;
        gpu = g_Gpu;
        gpuHapR = g_GpuHapR;

        return true;
	}
	else
		return false;
}

BOOL WINAPI DllMain(HANDLE hInstance, DWORD fdwReason, LPVOID lpReserved)
{
	if (fdwReason == DLL_PROCESS_ATTACH)
		hDllInstance = (HINSTANCE)hInstance;

	return TRUE;   // Indicate that the DLL was initialized successfully.
}
