#include "stdafx.h"

/// @brief 接收 Windows DLL 生命週期通知並回傳 TRUE。
/// @param ul_reason_for_call 程序或執行緒的載入或卸載原因。
BOOL APIENTRY DllMain(HMODULE, DWORD ul_reason_for_call, LPVOID)
{
	switch (ul_reason_for_call)
	{
	case DLL_PROCESS_ATTACH:
	case DLL_THREAD_ATTACH:
	case DLL_THREAD_DETACH:
	case DLL_PROCESS_DETACH:
		break;
	}
	return TRUE;
}
