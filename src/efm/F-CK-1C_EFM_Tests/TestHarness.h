#pragma once

#include <cmath>
#include <cstdio>

namespace Tests
{
/// @brief 測試斷言的表達式及來源位置
struct CheckLocation
{
	const char* expression;
	const char* file;
	int line;
};

/// @brief 近似值測試的誤差容許值及斷言位置
struct NearCheck
{
	double tolerance;
	CheckLocation location;
};

/// @brief 累計並輸出原生測試斷言結果
class Context
{
public:
	/// @brief 記錄布林斷言結果，失敗時印出表達式及來源位置
	void expect(bool condition, const CheckLocation& location)
	{
		++checks_;
		if (condition)
		{
			return;
		}

		++failures_;
		std::printf("FAIL %s:%d: %s\n", location.file, location.line, location.expression);
	}

	/// @brief 以指定絕對誤差比較兩個數值，失敗時印出來源位置與比較資訊
	void expect_near(double actual, double expected, const NearCheck& check)
	{
		++checks_;
		if (std::fabs(actual - expected) <= check.tolerance)
		{
			return;
		}

		++failures_;
		std::printf("FAIL %s:%d: %s (actual=%.12f expected=%.12f tolerance=%.12f)\n",
		            check.location.file,
		            check.location.line,
		            check.location.expression,
		            actual,
		            expected,
		            check.tolerance);
	}

	/// @brief 印出斷言統計，依是否有失敗回傳測試程序狀態碼
	int finish() const
	{
		std::printf("EFM tests: %d checks, %d failures\n", checks_, failures_);
		return failures_ == 0 ? 0 : 1;
	}

private:
	int checks_ = 0;
	int failures_ = 0;
};
}

#define TEST_EXPECT(context, expression) (context).expect((expression), { #expression, __FILE__, __LINE__ })

#define TEST_EXPECT_NEAR(context, actual, expected, tolerance)                                                         \
	(context).expect_near((actual), (expected), { (tolerance), { #actual " ~= " #expected, __FILE__, __LINE__ } })
