#include "TestHarness.h"

#include "DcsBridge/Internal/OutputStore.h"

#include <atomic>
#include <chrono>
#include <thread>

namespace
{
constexpr int kRaceIterations = 20000;
constexpr int kMassRaceIterations = 5000;
constexpr std::chrono::seconds kMassRaceTimeout(10);
constexpr int kAlternatingSamplePeriod = 2;
constexpr double kFirstMarker = 1000.0;
constexpr double kSecondMarker = 2000.0;
constexpr double kForceXOffset = 1.0;
constexpr double kForceYOffset = 2.0;
constexpr double kForceZOffset = 3.0;
constexpr double kThrustOffset = 4.0;
constexpr double kRudderOffset = 5.0;
constexpr double kWheelSpinOffset = 6.0;
constexpr double kCompressionOffset = 7.0;
constexpr double kFuelOffset = 8.0;
constexpr double kShakeOffset = 9.0;
constexpr double kFirstMassDelta = 10.0;
constexpr double kSecondMassDelta = 20.0;

/// @brief 依時刻標記建立跨欄位可辨識的飛行輸出，供完整性檢查。
Core::FrameOutput make_output(double marker)
{
	Core::FrameOutput output;
	output.simulation_time_s = marker;
	output.availability.atmosphere = marker == kFirstMarker;
	output.force_moment.force_body_n = { marker + kForceXOffset, marker + kForceYOffset, marker + kForceZOffset };
	output.engines[0].switch_on = marker == kFirstMarker;
	output.engines[1].thrust_force_n = marker + kThrustOffset;
	output.controls.rudder_position_rad = marker + kRudderOffset;
	output.landing_gear.wheel_spin_phase_0_1[2] = marker + kWheelSpinOffset;
	output.suspension.wheels[1].compression_m = marker + kCompressionOffset;
	output.fuel.total_fuel_kg = marker + kFuelOffset;
	output.shake_amplitude_normalized = marker + kShakeOffset;
	return output;
}

/// @brief 建立帶指定質量變化及對應位移、慣量的可用輸出。
Core::FrameOutput make_mass_output(double mass)
{
	Core::FrameOutput output;
	output.mass_effect.available = true;
	output.mass_effect.delta = { mass,
		                         { mass + kForceXOffset, mass + kForceYOffset, mass + kForceZOffset },
		                         { mass + kRudderOffset, mass + kWheelSpinOffset, mass + kCompressionOffset } };
	return output;
}

/// @brief 核對輸出的旗標、力、引擎與操縱欄位是否符合指定標記。
bool has_complete_primary_output(const Core::FrameOutput& output, double marker, bool first)
{
	return output.availability.atmosphere == first && output.force_moment.force_body_n.x == marker + kForceXOffset &&
	       output.force_moment.force_body_n.z == marker + kForceZOffset && output.engines[0].switch_on == first &&
	       output.engines[1].thrust_force_n == marker + kThrustOffset &&
	       output.controls.rudder_position_rad == marker + kRudderOffset;
}

/// @brief 核對起落架、懸吊、燃油及震動欄位是否符合指定標記。
bool has_complete_secondary_output(const Core::FrameOutput& output, double marker)
{
	return output.landing_gear.wheel_spin_phase_0_1[2] == marker + kWheelSpinOffset &&
	       output.suspension.wheels[1].compression_m == marker + kCompressionOffset &&
	       output.fuel.total_fuel_kg == marker + kFuelOffset &&
	       output.shake_amplitude_normalized == marker + kShakeOffset;
}

/// @brief 確認飛行輸出屬於其中一筆已知樣本，且各類欄位一致。
bool is_complete_output(const Core::FrameOutput& output)
{
	const double marker = output.simulation_time_s;
	const bool first = marker == kFirstMarker;
	const bool known_marker = first || marker == kSecondMarker;
	return known_marker && has_complete_primary_output(output, marker, first) &&
	       has_complete_secondary_output(output, marker);
}

/// @brief 確認發布會複製來源，釋放清除輸出，重新發布可解除釋放狀態。
void test_lifecycle_and_immutable_copy(Tests::Context& context)
{
	DcsBridge::Internal::OutputStore store;
	TEST_EXPECT(context, !store.read());
	TEST_EXPECT(context, !store.is_released());

	// 確認發布後修改來源不影響已儲存的快照
	Core::FrameOutput start = make_output(kFirstMarker);
	store.publish(start);
	start.fuel.total_fuel_kg = -1.0;
	const auto first = store.read();
	TEST_EXPECT(context, first.has_value());
	if (!first)
	{
		return;
	}
	TEST_EXPECT(context, is_complete_output(*first));

	// 核對快照各自保有原先發布的標記
	const Core::FrameOutput next = make_output(kSecondMarker);
	TEST_EXPECT(context, first->simulation_time_s == kFirstMarker);
	store.publish(next);
	const auto second = store.read();
	TEST_EXPECT(context, second.has_value());
	if (!second)
	{
		return;
	}
	TEST_EXPECT(context, is_complete_output(*second));
	TEST_EXPECT(context, second->simulation_time_s == kSecondMarker);

	// 確認釋放會清除快照並標示釋放狀態
	store.mark_released();
	TEST_EXPECT(context, !store.read());
	TEST_EXPECT(context, store.is_released());

	// 驗證發布新輸出可解除釋放狀態
	store.publish(make_output(kFirstMarker));
	const auto restarted = store.read();
	TEST_EXPECT(context, restarted.has_value());
	if (!restarted)
	{
		return;
	}
	TEST_EXPECT(context, is_complete_output(*restarted));
	TEST_EXPECT(context, !store.is_released());
}

/// @brief 確認並行發布與讀取時只觀察到完整輸出，不會混用兩筆樣本的欄位。
void test_concurrent_publish_and_read(Tests::Context& context)
{
	DcsBridge::Internal::OutputStore store;
	store.publish(make_output(kFirstMarker));
	std::atomic<bool> complete_outputs_only(true);

	// 交替發布兩筆可辨別的輸出
	std::thread writer(
	    [&]()
	    {
		    for (int index = 0; index < kRaceIterations; ++index)
		    {
			    store.publish(make_output(index % kAlternatingSamplePeriod == 0 ? kFirstMarker : kSecondMarker));
		    }
	    });

	// 確認讀到的各類欄位屬於同一筆輸出
	std::thread reader(
	    [&]()
	    {
		    for (int index = 0; index < kRaceIterations; ++index)
		    {
			    const std::optional<Core::FrameOutput> output = store.read();
			    if (!output || !is_complete_output(*output))
			    {
				    complete_outputs_only.store(false, std::memory_order_relaxed);
			    }
		    }
	    });
	writer.join();
	reader.join();
	TEST_EXPECT(context, complete_outputs_only.load(std::memory_order_relaxed));
}

/// @brief 核對待交付質量變化的順序與內容，並確認逐筆取完後佇列為空。
void test_mass_delta_queue_preserves_order(Tests::Context& context)
{
	DcsBridge::Internal::OutputStore store;
	store.publish(make_mass_output(kFirstMassDelta));
	store.publish(make_mass_output(kSecondMassDelta));

	// 依發布順序取出並核對質量與慣量
	const Core::MassDeltaResult first = store.take_mass_delta();
	const Core::MassDeltaResult second = store.take_mass_delta();
	TEST_EXPECT(context, first.available);
	TEST_EXPECT(context, second.available);
	TEST_EXPECT_NEAR(context, first.delta.mass_kg, kFirstMassDelta, 0.0);
	TEST_EXPECT_NEAR(context, second.delta.mass_kg, kSecondMassDelta, 0.0);
	TEST_EXPECT_NEAR(context, first.delta.position_body_m.x, kFirstMassDelta + kForceXOffset, 0.0);
	TEST_EXPECT_NEAR(context, second.delta.moment_of_inertia_delta_kg_m2.z, kSecondMassDelta + kCompressionOffset, 0.0);
	TEST_EXPECT(context, !store.take_mass_delta().available);
}

/// @brief 確認發布起始輸出和釋放都會清除尚未交付的質量變化。
void test_flight_boundaries_clear_mass_delta_queue(Tests::Context& context)
{
	DcsBridge::Internal::OutputStore store;
	// 確認開始飛行會清空待交付佇列
	store.publish(make_mass_output(kFirstMassDelta));
	store.publish_start(make_output(kFirstMarker));
	TEST_EXPECT(context, !store.take_mass_delta().available);

	// 確認釋放飛行也會清空待交付佇列
	store.publish(make_mass_output(kSecondMassDelta));
	store.mark_released();
	TEST_EXPECT(context, !store.take_mass_delta().available);
}

/// @brief 在期限內核對並行發布和取出的質量變化筆數、順序與剩餘佇列。
void test_concurrent_mass_publish_and_take(Tests::Context& context)
{
	DcsBridge::Internal::OutputStore store;
	std::atomic<bool> ordered(true);
	std::atomic<bool> writer_finished(false);
	int received = 0;
	const auto deadline = std::chrono::steady_clock::now() + kMassRaceTimeout;

	// 依遞增值發布可用的質量變化
	std::thread writer(
	    [&store, &writer_finished]()
	    {
		    for (int index = 1; index <= kMassRaceIterations; ++index)
		    {
			    store.publish(make_mass_output(static_cast<double>(index)));
		    }
		    writer_finished.store(true, std::memory_order_release);
	    });

	// 在期限內取出變化並核對順序
	std::thread reader(
	    [&store, &ordered, &writer_finished, &received, deadline]()
	    {
		    while (received < kMassRaceIterations && std::chrono::steady_clock::now() < deadline)
		    {
			    const bool finished = writer_finished.load(std::memory_order_acquire);
			    const Core::MassDeltaResult result = store.take_mass_delta();
			    if (!result.available)
			    {
				    if (finished)
				    {
					    break;
				    }
				    std::this_thread::yield();
				    continue;
			    }
			    if (result.delta.mass_kg != static_cast<double>(received + 1))
			    {
				    ordered.store(false, std::memory_order_relaxed);
			    }
			    ++received;
		    }
	    });

	// 確認寫入全部交付且佇列已清空
	writer.join();
	reader.join();
	if (received != kMassRaceIterations)
	{
		std::printf("mass publish/take incomplete: received=%d expected=%d timeout_s=%lld\n",
		            received,
		            kMassRaceIterations,
		            static_cast<long long>(kMassRaceTimeout.count()));
	}
	TEST_EXPECT(context, received == kMassRaceIterations);
	TEST_EXPECT(context, ordered.load(std::memory_order_relaxed));
	TEST_EXPECT(context, !store.take_mass_delta().available);
}
}

void run_output_store_tests(Tests::Context& context)
{
	test_lifecycle_and_immutable_copy(context);
	test_concurrent_publish_and_read(context);
	test_mass_delta_queue_preserves_order(context);
	test_flight_boundaries_clear_mass_delta_queue(context);
	test_concurrent_mass_publish_and_take(context);
}
