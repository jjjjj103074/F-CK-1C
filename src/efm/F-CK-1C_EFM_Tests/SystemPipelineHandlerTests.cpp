#include "SystemPipelineTestFixture.h"

#include <stdexcept>

namespace
{
using namespace Core;
using namespace Core::Systems;
using namespace SystemPipelineTest;

constexpr double kCommandValue = 0.75;
constexpr double kNeutralValue = 0.0;
constexpr double kDamagedIntegrity = 0.5;
constexpr double kTolerance = 1e-12;
constexpr std::size_t kFirstDamageSegment = 0;
constexpr std::size_t kRepairSubscriberCount = 2;
constexpr int kNoHandlerCalls = 0;
constexpr int kOneHandlerCall = 1;

/// @brief 依系統識別與初始化動作建立只用於註冊處理器的測試系統。
SystemDefinition handler_system(const std::string& id, const SetupAction& setup)
{
	return { id, setup, no_step() };
}

/// @brief 建立具備全部必要回呼的燃油管理處理器。
FuelManagementHandlers complete_fuel_management()
{
	return { []()
		     {
		         return FlightFuelState{};
		     },
		     []()
		     {
		         return FuelData{};
		     },
		     [](double)
		     {
		     },
		     [](const ExternalFuelInput&)
		     {
		     },
		     [](bool)
		     {
		     } };
}

/// @brief 驗證缺少燃油管理回呼時建立 Pipeline 失敗。
void test_incomplete_fuel_management_fails(Tests::Context& context)
{
	const SystemDefinition system = { "fuel",
		                              [](SystemSetup& setup)
		                              {
		                                  setup.publish(AircraftDataKeys::kFuelData, FuelData{});
		                                  setup.register_fuel_management({});
		                              },
		                              no_step() };
	TEST_EXPECT(context, construction_throws({ entry(system) }));
}

/// @brief 驗證燃油管理處理器必須由燃油資料的發布者註冊。
void test_fuel_management_requires_fuel_data_owner(Tests::Context& context)
{
	const SystemDefinition manager = handler_system("manager",
	                                                [](SystemSetup& setup)
	                                                {
		                                                setup.register_fuel_management(complete_fuel_management());
	                                                });

	// 由另一個系統發布燃油資料
	const SystemDefinition publisher = { "publisher",
		                                 [](SystemSetup& setup)
		                                 {
		                                     setup.publish(AircraftDataKeys::kFuelData, FuelData{});
		                                 },
		                                 no_step() };
	TEST_EXPECT(context, construction_throws({ entry(manager), entry(publisher) }));
}

/// @brief 驗證重複註冊燃油管理處理器時建立 Pipeline 失敗。
void test_duplicate_fuel_management_registration_fails(Tests::Context& context)
{
	const SystemDefinition system = { "fuel",
		                              [](SystemSetup& setup)
		                              {
		                                  setup.publish(AircraftDataKeys::kFuelData, FuelData{});
		                                  setup.register_fuel_management(complete_fuel_management());
		                                  setup.register_fuel_management(complete_fuel_management());
		                              },
		                              no_step() };
	TEST_EXPECT(context, construction_throws({ entry(system) }));
}

/// @brief 驗證兩個系統無法註冊相同的指令。
void test_duplicate_command_handler_fails(Tests::Context& context)
{
	const SetupAction register_pitch = [](SystemSetup& setup)
	{
		setup.register_command_handler(CommandId::SetPitchAxis,
		                               [](const SystemActionContext&, const Command&)
		                               {
		                               });
	};
	TEST_EXPECT(context,
	            construction_throws({ entry(handler_system("first", register_pitch)),
	                                  entry(handler_system("second", register_pitch)) }));
}

/// @brief 驗證未註冊的指令會回傳未處理狀態。
void test_unregistered_command_is_explicitly_ignored(Tests::Context& context)
{
	SystemPipeline pipeline(flight_setup(), {});
	const DispatchResult result = pipeline.send({ CommandId::SetPitchAxis, kCommandValue });
	TEST_EXPECT(context, result == DispatchResult::Unhandled);
}

/// @brief 驗證指令先更新請求值，致動器指令於系統更新時才發布。
void test_command_only_changes_next_step_request(Tests::Context& context)
{
	auto requested = std::make_shared<double>(kNeutralValue);
	const SystemDefinition system = {
		"controlled",
		[requested](SystemSetup& setup)
		{
		    setup.publish(AircraftDataKeys::kFlightControlActuatorCommand, actuator_command(kNeutralValue));
		    setup.register_command_handler(CommandId::SetPitchAxis,
		                                   [requested](const SystemActionContext&, const Command& command)
		                                   {
			                                   *requested = command.value_normalized;
		                                   });
		},
		[requested](const AircraftDataView&, SystemResult& result)
		{
		    result.publish(AircraftDataKeys::kFlightControlActuatorCommand, actuator_command(*requested));
		}
	};
	SystemPipeline pipeline(flight_setup(), { entry(system) });

	// 確認接收指令後保留已發布的值
	TEST_EXPECT(context, pipeline.send({ CommandId::SetPitchAxis, kCommandValue }) == DispatchResult::Handled);
	TEST_EXPECT_NEAR(context,
	                 pipeline.snapshot()
	                     .read(AircraftDataKeys::kFlightControlActuatorCommand)
	                     .symmetric_stabilator_demand_normalized,
	                 kNeutralValue,
	                 kTolerance);
	TEST_EXPECT_NEAR(context,
	                 step_pipeline(pipeline)
	                     .read(AircraftDataKeys::kFlightControlActuatorCommand)
	                     .symmetric_stabilator_demand_normalized,
	                 kCommandValue,
	                 kTolerance);
}

/// @brief 驗證指令處理器取得 Pipeline 目前的模擬時間。
void test_handler_receives_current_simulation_time(Tests::Context& context)
{
	auto captured = std::make_shared<SystemScheduledTime>();
	const SystemDefinition system =
	    handler_system("timed",
	                   [captured](SystemSetup& setup)
	                   {
		                   setup.register_command_handler(CommandId::SetPitchAxis,
		                                                  [captured](const SystemActionContext& action, const Command&)
		                                                  {
			                                                  *captured = action.simulation_time;
		                                                  });
	                   });
	SystemPipeline pipeline(flight_setup(), { entry(system) });
	(void)step_pipeline(pipeline);
	(void)pipeline.send({ CommandId::SetPitchAxis, kCommandValue });
	TEST_EXPECT(context, *captured == pipeline.advanced_through());
}

/// @brief 驗證相同損傷區域只能由一個系統註冊。
void test_duplicate_damage_owner_fails(Tests::Context& context)
{
	const SetupAction register_left_wing = [](SystemSetup& setup)
	{
		setup.register_damage_handler(DamageArea::LeftWing,
		                              [](const SystemActionContext&, const DamageEvent&)
		                              {
		                              });
	};
	TEST_EXPECT(context,
	            construction_throws({ entry(handler_system("first", register_left_wing)),
	                                  entry(handler_system("second", register_left_wing)) }));
}

/// @brief 驗證損傷只送至對應區域的系統，無對應系統時回傳未處理狀態。
void test_damage_routes_to_semantic_owner(Tests::Context& context)
{
	auto left_hits = std::make_shared<int>(kNoHandlerCalls);
	auto right_hits = std::make_shared<int>(kNoHandlerCalls);
	const SystemDefinition left =
	    handler_system("left",
	                   [left_hits](SystemSetup& setup)
	                   {
		                   setup.register_damage_handler(DamageArea::LeftWing,
		                                                 [left_hits](const SystemActionContext&, const DamageEvent&)
		                                                 {
			                                                 ++*left_hits;
		                                                 });
	                   });
	const SystemDefinition right =
	    handler_system("right",
	                   [right_hits](SystemSetup& setup)
	                   {
		                   setup.register_damage_handler(DamageArea::RightWing,
		                                                 [right_hits](const SystemActionContext&, const DamageEvent&)
		                                                 {
			                                                 ++*right_hits;
		                                                 });
	                   });

	// 以相反的註冊順序驗證損傷路由
	SystemPipeline pipeline(flight_setup(), { entry(right), entry(left) });
	TEST_EXPECT(context,
	            pipeline.apply({ DamageArea::LeftWing, kFirstDamageSegment, kDamagedIntegrity }) ==
	                DispatchResult::Handled);
	TEST_EXPECT(context, *left_hits == kOneHandlerCall);
	TEST_EXPECT(context, *right_hits == kNoHandlerCalls);
	TEST_EXPECT(context,
	            pipeline.apply({ DamageArea::Tail, kFirstDamageSegment, kDamagedIntegrity }) ==
	                DispatchResult::Unhandled);
}

/// @brief 驗證修復事件會送至所有註冊的處理器並回傳數量。
void test_repair_reaches_every_subscriber(Tests::Context& context)
{
	auto first_repairs = std::make_shared<int>(kNoHandlerCalls);
	auto second_repairs = std::make_shared<int>(kNoHandlerCalls);
	const SystemDefinition first =
	    handler_system("first",
	                   [first_repairs](SystemSetup& setup)
	                   {
		                   setup.register_repair_handler(
		                       [first_repairs](const SystemActionContext&, const RepairEvent&)
		                       {
			                       ++*first_repairs;
		                       });
	                   });
	const SystemDefinition second =
	    handler_system("second",
	                   [second_repairs](SystemSetup& setup)
	                   {
		                   setup.register_repair_handler(
		                       [second_repairs](const SystemActionContext&, const RepairEvent&)
		                       {
			                       ++*second_repairs;
		                       });
	                   });
	SystemPipeline pipeline(flight_setup(), { entry(first), entry(second) });
	TEST_EXPECT(context, pipeline.apply(RepairEvent{}) == kRepairSubscriberCount);
	TEST_EXPECT(context, *first_repairs == kOneHandlerCall);
	TEST_EXPECT(context, *second_repairs == kOneHandlerCall);
}

/// @brief 驗證指令處理器失敗時保留原快照並帶出系統執行錯誤。
void test_handler_error_does_not_publish_frame(Tests::Context& context)
{
	const SystemDefinition system = {
		"throwing",
		[](SystemSetup& setup)
		{
		    setup.publish(AircraftDataKeys::kFlightControlActuatorCommand, actuator_command(kNeutralValue));
		    setup.register_command_handler(CommandId::SetPitchAxis,
		                                   [](const SystemActionContext&, const Command&)
		                                   {
			                                   throw std::runtime_error("expected handler failure");
		                                   });
		},
		no_step()
	};
	SystemPipeline pipeline(flight_setup(), { entry(system) });
	expect_execution_error(context,
	                       [&pipeline]()
	                       {
		                       (void)pipeline.send({ CommandId::SetPitchAxis, kCommandValue });
	                       },
	                       { ExecutionOwnerType::System, "throwing", "handle_command", "expected handler failure" });
	TEST_EXPECT_NEAR(context,
	                 pipeline.snapshot()
	                     .read(AircraftDataKeys::kFlightControlActuatorCommand)
	                     .symmetric_stabilator_demand_normalized,
	                 kNeutralValue,
	                 kTolerance);
}
}

void run_system_pipeline_handler_tests(Tests::Context& context)
{
	test_incomplete_fuel_management_fails(context);
	test_fuel_management_requires_fuel_data_owner(context);
	test_duplicate_fuel_management_registration_fails(context);
	test_duplicate_command_handler_fails(context);
	test_unregistered_command_is_explicitly_ignored(context);
	test_command_only_changes_next_step_request(context);
	test_handler_receives_current_simulation_time(context);
	test_duplicate_damage_owner_fails(context);
	test_damage_routes_to_semantic_owner(context);
	test_repair_reaches_every_subscriber(context);
	test_handler_error_does_not_publish_frame(context);
}
