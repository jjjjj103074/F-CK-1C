#include "TestHarness.h"
#include "DebugTelemetryTestSupport.h"

#include "DcsBridge/Internal/DebugTelemetry/DebugTelemetryHub.h"

#include <atomic>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

namespace
{
using DcsBridge::Internal::DebugTelemetryHub;
using namespace std::chrono_literals;
constexpr auto kIsolatedPublishErrors = Core::DebugTelemetryPublishErrorPolicy::IsolateAndReport;

/// @brief 以指定名稱建立可辨識的測試通道描述。
Core::DebugTelemetryChannelDescriptor channel(const char* name)
{
	return { name, std::string("Label ") + name, Core::DebugTelemetryValueType::Double, "", "test channel" };
}

/// @brief 執行指定操作，並以布林值表示是否接到標準例外。
template <typename Action> bool throws(Action action)
{
	try
	{
		action();
	}
	catch (const std::exception&)
	{
		return true;
	}
	return false;
}

/// @brief 確認四種通道型別都能宣告及發布，文字內容完整保留。
void test_contract_supports_all_value_types(Tests::Context& context)
{
	Tests::RecordingDebugTelemetry telemetry;
	auto number = telemetry.declare_channel<double>(channel("number"));
	auto integer = telemetry.declare_channel<std::int64_t>(channel("integer"));
	auto boolean = telemetry.declare_channel<bool>(channel("boolean"));
	auto text = telemetry.declare_channel<std::string>(channel("text"));
	number.publish(1ns, 1.25);
	integer.publish(2ns, -7);
	boolean.publish(3ns, true);
	text.publish(4ns, std::string("alpha,beta\n\"quoted\""));
	TEST_EXPECT(context, telemetry.channels().size() == 4);
	TEST_EXPECT(context, telemetry.updates().size() == 4);
	if (telemetry.updates().size() != 4)
	{
		return;
	}
	TEST_EXPECT(context, std::get<std::string>(telemetry.updates()[3].value) == "alpha,beta\n\"quoted\"");
}

/// @brief 確認已發布資料不受隨後例外影響，未宣告通道則拒絕發布。
void test_publication_is_not_commit_bound(Tests::Context& context)
{
	Tests::RecordingDebugTelemetry telemetry;
	auto value = telemetry.declare_channel<double>(channel("operation"));
	value.publish(1ns, 4.0);
	TEST_EXPECT(context,
	            throws(
	                []()
	                {
		                throw std::runtime_error("failed");
	                }));

	// 確認後續例外未撤回遙測資料
	TEST_EXPECT(context, telemetry.updates().size() == 1);
	if (telemetry.updates().size() != 1)
	{
		return;
	}
	TEST_EXPECT(context, std::get<double>(telemetry.updates()[0].value) == 4.0);

	// 確認未宣告的通道拒絕發布
	Core::DebugTelemetryChannel<double> undeclared;
	TEST_EXPECT(context,
	            throws(
	                [&undeclared]()
	                {
		                undeclared.publish(0ns, 1.0);
	                }));
}

/// @brief 核對 64 Hz 取樣時刻與各時刻可見的數值，並檢查最新快照。
void test_latest_values_and_64_hz_resampling(Tests::Context& context)
{
	DebugTelemetryHub hub(kIsolatedPublishErrors);
	hub.begin_flight();
	// 設定跨取樣時刻變動的數值通道與固定文字通道
	auto number = hub.declare_channel<double>(channel("number"));
	auto text = hub.declare_channel<std::string>(channel("text"));
	number.publish(0ns, 1.0);
	text.publish(0ns, std::string("initial"));
	hub.seal_schema();
	number.publish(10ms, 2.0);
	number.publish(20ms, 3.0);

	// 核對各取樣時刻所取到的數值
	const auto samples = hub.sample_through(40ms);
	TEST_EXPECT(context, samples.size() == 3);
	if (samples.size() != 3)
	{
		return;
	}
	for (const auto& sample : samples)
	{
		TEST_EXPECT(context, sample.values.size() == 2 && sample.values[0].has_value());
		if (sample.values.size() != 2 || !sample.values[0])
		{
			return;
		}
	}
	TEST_EXPECT(context, samples[0].simulation_time == 0ns);
	TEST_EXPECT(context, samples[1].simulation_time == 15'625'000ns);
	TEST_EXPECT(context, samples[2].simulation_time == 31'250'000ns);
	TEST_EXPECT(context, std::get<double>(*samples[0].values[0]) == 1.0);
	TEST_EXPECT(context, std::get<double>(*samples[1].values[0]) == 2.0);
	TEST_EXPECT(context, std::get<double>(*samples[2].values[0]) == 3.0);

	// 確認最新快照保留最後的數值與文字
	const auto latest = hub.latest_snapshot();
	TEST_EXPECT(context, latest.values.size() == 2 && latest.values[0] && latest.values[1]);
	if (latest.values.size() != 2 || !latest.values[0] || !latest.values[1])
	{
		return;
	}
	TEST_EXPECT(context, std::get<double>(*latest.values[0]) == 3.0);
	TEST_EXPECT(context, std::get<std::string>(*latest.values[1]) == "initial");
}

/// @brief 確認跨飛行的通道配置保持一致，拒絕重複、缺項或描述不同的配置。
void test_schema_is_stable_between_flights(Tests::Context& context)
{
	DebugTelemetryHub hub(kIsolatedPublishErrors);
	hub.begin_flight();
	// 建立固定通道配置並拒絕重複宣告
	(void)hub.declare_channel<double>(channel("stable"));
	TEST_EXPECT(context,
	            throws(
	                [&hub]()
	                {
		                (void)hub.declare_channel<double>(channel("stable"));
	                }));
	hub.seal_schema();

	// 確認下一飛行可沿用相同的通道描述
	hub.release_flight();
	hub.begin_flight();
	(void)hub.declare_channel<double>(channel("stable"));
	hub.seal_schema();

	// 拒絕未完整重新宣告的通道配置
	hub.release_flight();
	hub.begin_flight();
	TEST_EXPECT(context,
	            throws(
	                [&hub]()
	                {
		                hub.seal_schema();
	                }));

	// 拒絕名稱相同但描述不同的通道
	hub.release_flight();
	hub.begin_flight();
	auto changed = channel("stable");
	changed.label = "Changed Label";
	TEST_EXPECT(context,
	            throws(
	                [&hub, changed]() mutable
	                {
		                (void)hub.declare_channel<double>(std::move(changed));
	                }));
}

/// @brief 確認通道宣告與時間順序錯誤可辨識，並核對發布錯誤狀態。
void test_descriptor_and_time_errors_are_explicit(Tests::Context& context)
{
	DebugTelemetryHub hub(kIsolatedPublishErrors);
	hub.begin_flight();
	TEST_EXPECT(context,
	            throws(
	                [&hub]()
	                {
		                (void)hub.declare_channel<double>(channel(""));
	                }));

	// 驗證時間倒退會累計失敗並保留首筆錯誤
	auto value = hub.declare_channel<double>(channel("value"));
	value.publish(5ms, 1.0);
	value.publish(4ms, 2.0);
	value.publish(3ms, 3.0);
	const auto status = hub.status();
	TEST_EXPECT(context, status.publication_failed);
	TEST_EXPECT(context, std::string(status.message.data()).find("monotonic") != std::string::npos);
	TEST_EXPECT(context, status.channel_id == 0);
	TEST_EXPECT(context, status.simulation_time_ns == 4'000'000);
	TEST_EXPECT(context, status.flight_failure_count == 2);

	// 確認通道配置封存後拒絕新增通道
	hub.seal_schema();
	TEST_EXPECT(context,
	            throws(
	                [&hub]()
	                {
		                (void)hub.declare_channel<bool>(channel("late"));
	                }));
}

/// @brief 確認嚴格發布策略記錄失敗後會重新拋出例外。
void test_strict_publication_policy_rethrows(Tests::Context& context)
{
	DebugTelemetryHub hub(Core::DebugTelemetryPublishErrorPolicy::ReportAndRethrow);
	hub.begin_flight();
	auto value = hub.declare_channel<double>(channel("strict"));
	value.publish(2ms, 1.0);
	TEST_EXPECT(context,
	            throws(
	                [&value]()
	                {
		                value.publish(1ms, 2.0);
	                }));
	TEST_EXPECT(context, hub.status().publication_failed);
}

/// @brief 確認釋放後的新飛行從序號零取樣，並取得新飛行的通道值。
void test_flight_reset_restarts_sampling_sequence(Tests::Context& context)
{
	DebugTelemetryHub hub(kIsolatedPublishErrors);
	hub.begin_flight();
	// 建立首次飛行的起始取樣
	auto first = hub.declare_channel<double>(channel("value"));
	first.publish(0ns, 1.0);
	hub.seal_schema();
	const auto first_samples = hub.sample_through(0ns);
	TEST_EXPECT(context, first_samples.size() == 1);
	if (first_samples.size() != 1)
	{
		return;
	}
	TEST_EXPECT(context, first_samples[0].sequence == 0);

	// 確認新飛行從序號零取樣且沒有舊通道值
	hub.release_flight();
	hub.begin_flight();
	auto second = hub.declare_channel<double>(channel("value"));
	second.publish(0ns, 2.0);
	hub.seal_schema();
	const auto second_samples = hub.sample_through(0ns);
	TEST_EXPECT(context, second_samples.size() == 1);
	if (second_samples.size() != 1)
	{
		return;
	}
	const auto& sample = second_samples[0];
	TEST_EXPECT(context, sample.values.size() == 1 && sample.values[0].has_value());
	if (sample.values.size() != 1 || !sample.values[0])
	{
		return;
	}
	TEST_EXPECT(context, sample.sequence == 0);
	TEST_EXPECT(context, std::get<double>(*sample.values[0]) == 2.0);
}

/// @brief 確認並行發布與讀取的快照始終維持通道與值陣列長度一致。
void test_concurrent_latest_snapshot_is_complete(Tests::Context& context)
{
	DebugTelemetryHub hub(kIsolatedPublishErrors);
	hub.begin_flight();
	auto value = hub.declare_channel<std::int64_t>(channel("counter"));
	hub.seal_schema();
	std::atomic<bool> invalid_snapshot = false;
	std::thread reader(
	    [&hub, &invalid_snapshot]()
	    {
		    for (int index = 0; index < 100; ++index)
		    {
			    const auto snapshot = hub.latest_snapshot();
			    if (snapshot.channels.size() != snapshot.values.size())
			    {
				    invalid_snapshot.store(true);
			    }
		    }
	    });
	std::vector<std::thread> publishers;
	for (std::int64_t index = 0; index < 8; ++index)
	{
		publishers.emplace_back(
		    [value, index]()
		    {
			    value.publish(1ms, index);
		    });
	}
	for (std::thread& publisher : publishers)
		publisher.join();
	reader.join();
	const auto snapshot = hub.latest_snapshot();
	TEST_EXPECT(context, !invalid_snapshot.load());
	TEST_EXPECT(context, snapshot.channels.size() == 1);
	TEST_EXPECT(context, snapshot.values.size() == 1);
	if (snapshot.values.size() != 1)
	{
		return;
	}
	TEST_EXPECT(context, snapshot.values[0].has_value());
}

}

void run_debug_telemetry_hub_tests(Tests::Context& context)
{
	test_contract_supports_all_value_types(context);
	test_publication_is_not_commit_bound(context);
	test_latest_values_and_64_hz_resampling(context);
	test_schema_is_stable_between_flights(context);
	test_descriptor_and_time_errors_are_explicit(context);
	test_strict_publication_policy_rethrows(context);
	test_flight_reset_restarts_sampling_sequence(context);
	test_concurrent_latest_snapshot_is_complete(context);
}
