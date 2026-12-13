#pragma once

// 依建置目標選擇 DLL 匯出或匯入宣告
#ifdef F_CK_1C_EFM_EXPORTS
#define F_CK_1C_EFM_API __declspec(dllexport)
#else
#define F_CK_1C_EFM_API __declspec(dllimport)
#endif
