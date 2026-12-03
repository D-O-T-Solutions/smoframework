// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
// Characterize the real service -> bridge/kernel -> plan -> contract composition.

#include <core/runtime/contract_interface.hpp>
#include <core/runtime/runtime_kernel_service.hpp>

#include <cstdio>
#include <memory>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>
#include <vector>

namespace {

    using namespace smo::runtime;
    using Arguments = std::unordered_map<std::string, std::string>;

#define CHECK(condition)                                                                                               \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!(condition))                                                                                              \
        {                                                                                                              \
            std::printf("\n  %s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            return false;                                                                                              \
        }                                                                                                              \
    } while (false)

    struct InvocationLog
    {
        std::vector<ContractInput> calls;
    };

    class RecordingContract final : public NativeContract
    {
    public:
        RecordingContract(const std::string& id, InvocationLog& log) : NativeContract(make_metadata(id)), log_(log) {}

        smo::Result<ContractResult> execute(const ContractInput& input, const RuntimeContext&) override
        {
            log_.calls.push_back(input);
            auto result = ContractResult::ok("executed:" + input.method);
            result.binary = {4, 2};
            result.metrics.emplace("recorded_method", ContextValue(input.method));
            result.next_actions.push_back(ActionNotify{"test.observer", input.method, {{"contract", id()}}});
            return result;
        }

    private:
        static ContractMetadata make_metadata(const std::string& id)
        {
            ContractMetadata metadata;
            metadata.id = id;
            metadata.name = "Runtime composition recording contract";
            metadata.version = "1.0.0";
            return metadata;
        }

        InvocationLog& log_;
    };

    class BusinessFailureContract final : public NativeContract
    {
    public:
        explicit BusinessFailureContract(InvocationLog& log) : NativeContract(make_metadata()), log_(log) {}

        smo::Result<ContractResult> execute(const ContractInput& input, const RuntimeContext&) override
        {
            log_.calls.push_back(input);
            ContractResult result;
            result.status = ContractResult::Status::Error;
            result.data = "quantity must be positive";
            return result;
        }

    private:
        static ContractMetadata make_metadata()
        {
            ContractMetadata metadata;
            metadata.id = "test.business_failure";
            metadata.name = "Completed business failure";
            metadata.version = "1.0.0";
            return metadata;
        }

        InvocationLog& log_;
    };

    smo::Packet make_packet(uint32_t opcode, const std::string& payload)
    {
        smo::Packet packet;
        packet.opcode_id = opcode;
        packet.payload.assign(payload.begin(), payload.end());
        return packet;
    }

    void register_recording_contract(Dispatcher& dispatcher, const std::string& id, InvocationLog& log)
    {
        dispatcher.register_contract(id, std::make_unique<RecordingContract>(id, log));
    }

    bool check_invocation(const InvocationLog& log, size_t index, const std::string& method, const Arguments& arguments)
    {
        CHECK(log.calls.size() > index);
        CHECK(log.calls[index].method == method);
        auto recorded_arguments = log.calls[index].arguments.get<Arguments>();
        CHECK(recorded_arguments);
        CHECK(recorded_arguments.value() == arguments);
        return true;
    }

    bool check_output(smo::Result<RuntimeResult>& result, const std::string& method, const std::string& contract_id)
    {
        CHECK(result);
        CHECK(result.value().status == RuntimeResult::Status::Success);
        CHECK(!result.value().execution_id.empty());
        CHECK(result.value().output.has_value());
        const auto& output = *result.value().output;
        CHECK(output.status == ContractResult::Status::Success);
        CHECK(output.data == "executed:" + method);
        CHECK(output.binary == std::vector<uint8_t>({4, 2}));
        auto metric = result.value().metrics.find("recorded_method");
        CHECK(metric != result.value().metrics.end());
        CHECK(metric->second.to_string() == method);
        CHECK(output.next_actions.size() == 1);
        CHECK(result.value().next_actions.size() == 1);
        const auto* output_notification = std::get_if<ActionNotify>(&output.next_actions.front());
        const auto* notification = std::get_if<ActionNotify>(&result.value().next_actions.front());
        CHECK(output_notification != nullptr);
        CHECK(notification != nullptr);
        CHECK(notification->target == "test.observer");
        CHECK(notification->message == method);
        CHECK(notification->metadata == Arguments({{"contract", contract_id}}));
        CHECK(output_notification->target == notification->target);
        CHECK(output_notification->message == notification->message);
        CHECK(output_notification->metadata == notification->metadata);
        return true;
    }

    bool owned_graph_executes_kernel_and_bridge()
    {
        EventBus bus;
        OutputManager output;
        InvocationLog log;
        RuntimeKernelService service(bus, output);
        register_recording_contract(service.dispatcher(), "test.recording", log);
        service.bridge().register_route(0x7010, "test.recording", "route_default");

        RuntimeRequest request;
        request.contract_id = "test.recording";
        request.input = ContractInput::with_map("kernel_method", {{"message", "from kernel"}});
        auto direct_result = service.kernel().execute(request);
        CHECK(check_output(direct_result, "kernel_method", "test.recording"));
        CHECK(log.calls.size() == 1);
        CHECK(check_invocation(log, 0, "kernel_method", {{"message", "from kernel"}}));

        auto packet_result = service.bridge().bridge(
            make_packet(0x7010, R"({"method":"packet_method","message":"from bridge","key":"value"})"));
        CHECK(check_output(packet_result, "packet_method", "test.recording"));
        CHECK(log.calls.size() == 2);
        CHECK(check_invocation(log, 1, "packet_method", {{"message", "from bridge"}, {"key", "value"}}));
        CHECK(direct_result.value().execution_id != packet_result.value().execution_id);
        return true;
    }

    bool single_and_repeated_execution_record_only_correlated_outputs()
    {
        EventBus bus;
        OutputManager output;
        InvocationLog log;
        RuntimeKernelService service(bus, output);
        const std::string contract_id = "test.output_accounting";
        register_recording_contract(service.dispatcher(), contract_id, log);
        CHECK(output.result_count() == 0);

        auto check_records = [&](const std::vector<std::string>& execution_ids) {
            CHECK(output.result_count() == execution_ids.size());
            const auto summary = output.get_summary();
            CHECK(summary.total == execution_ids.size());
            CHECK(summary.success == execution_ids.size());
            CHECK(summary.denied == 0);
            CHECK(summary.timeout == 0);
            CHECK(summary.offline == 0);
            CHECK(summary.error == 0);
            CHECK(summary.by_contract.size() == 1);
            CHECK(summary.by_contract.at(contract_id) == execution_ids.size());
            const auto all = output.drill_down({});
            CHECK(all.results.size() == execution_ids.size());
            for (const auto& execution_id : execution_ids)
            {
                OutputManager::DrillFilter filter;
                filter.execution_id = execution_id;
                const auto correlated = output.drill_down(filter);
                CHECK(correlated.results.size() == 1);
                const auto& row = correlated.results.front();
                CHECK(row.contract_id == contract_id);
                CHECK(row.execution_id == execution_id);
                CHECK(row.status == "success");
                CHECK(row.error_message.empty());
            }
            return true;
        };

        RuntimeRequest request;
        request.contract_id = contract_id;
        request.input = ContractInput::with_map("first", {{"message", "first execution"}});
        auto first = service.kernel().execute(request);
        CHECK(check_output(first, "first", contract_id));
        CHECK(log.calls.size() == 1);
        CHECK(check_invocation(log, 0, "first", {{"message", "first execution"}}));
        CHECK(check_records({first.value().execution_id}));

        request.input = ContractInput::with_map("second", {{"message", "second execution"}});
        auto second = service.kernel().execute(request);
        CHECK(check_output(second, "second", contract_id));
        CHECK(log.calls.size() == 2);
        CHECK(check_invocation(log, 1, "second", {{"message", "second execution"}}));
        CHECK(first.value().execution_id != second.value().execution_id);
        CHECK(check_records({first.value().execution_id, second.value().execution_id}));
        return true;
    }

    bool completed_business_failure_records_the_returned_error_outcome()
    {
        EventBus bus;
        OutputManager output;
        InvocationLog log;
        RuntimeKernelService service(bus, output);
        service.dispatcher().register_contract("test.business_failure", std::make_unique<BusinessFailureContract>(log));
        RuntimeRequest request;
        request.contract_id = "test.business_failure";
        request.input = ContractInput::with_map("check_quantity", {{"quantity", "0"}});

        auto result = service.kernel().execute(request);
        CHECK(result);
        CHECK(result.value().status == RuntimeResult::Status::Error);
        CHECK(!result.value().is_success());
        CHECK(!result.value().execution_id.empty());
        CHECK(result.value().output.has_value());
        CHECK(result.value().output->status == ContractResult::Status::Error);
        CHECK(result.value().output->data == "quantity must be positive");
        CHECK(log.calls.size() == 1);
        CHECK(check_invocation(log, 0, "check_quantity", {{"quantity", "0"}}));

        CHECK(output.result_count() == 1);
        const auto summary = output.get_summary();
        CHECK(summary.total == 1);
        CHECK(summary.success == 0);
        CHECK(summary.error == 1);
        CHECK(summary.by_contract.size() == 1);
        CHECK(summary.by_contract.at(request.contract_id) == 1);
        CHECK(summary.error_samples == std::vector<std::string>({"quantity must be positive"}));
        OutputManager::DrillFilter filter;
        filter.execution_id = result.value().execution_id;
        const auto correlated = output.drill_down(filter);
        CHECK(correlated.results.size() == 1);
        const auto& row = correlated.results.front();
        CHECK(row.execution_id == result.value().execution_id);
        CHECK(row.contract_id == request.contract_id);
        CHECK(row.status == "error");
        CHECK(row.error_message == result.value().output->data);
        return true;
    }

    bool lifecycle_preserves_the_composed_graph()
    {
        EventBus bus;
        OutputManager output;
        InvocationLog log;
        RuntimeKernelService service(bus, output);
        register_recording_contract(service.dispatcher(), "test.lifecycle", log);
        service.bridge().register_route(0x7011, "test.lifecycle", "invoke");
        auto* dispatcher = &service.dispatcher();
        auto* kernel = &service.kernel();
        auto* bridge = &service.bridge();
        CHECK(service.initialize());
        service.tick(123);
        auto first = service.bridge().bridge(make_packet(0x7011, R"({"method":"before_shutdown"})"));
        CHECK(check_output(first, "before_shutdown", "test.lifecycle"));
        service.shutdown();
        CHECK(service.initialize());
        service.tick(456);
        CHECK(&service.dispatcher() == dispatcher);
        CHECK(&service.kernel() == kernel);
        CHECK(&service.bridge() == bridge);
        CHECK(service.dispatcher().has_contract("test.lifecycle"));
        CHECK(service.bridge().resolve(0x7011) != nullptr);
        auto second = service.bridge().bridge(make_packet(0x7011, R"({"method":"after_initialize"})"));
        CHECK(check_output(second, "after_initialize", "test.lifecycle"));
        CHECK(log.calls.size() == 2);
        CHECK(check_invocation(log, 0, "before_shutdown", {}));
        CHECK(check_invocation(log, 1, "after_initialize", {}));
        service.shutdown();
        return true;
    }

    bool borrowed_graph_uses_external_dispatcher_and_resolver()
    {
        EventBus bus;
        OutputManager output;
        Dispatcher dispatcher;
        PlanResolver resolver;
        InvocationLog alias_log;
        InvocationLog target_log;
        RuntimeKernelService service(RuntimeKernelService::Dependencies{bus, output, dispatcher, resolver});
        CHECK(&service.dispatcher() == &dispatcher);
        // Register after construction to prove the service borrows the live graph.
        register_recording_contract(dispatcher, "test.alias", alias_log);
        register_recording_contract(dispatcher, "test.target", target_log);
        resolver.register_provider("test.alias", [](const std::string& plan_id) {
            ExecutionPlan plan;
            plan.plan_id = plan_id;
            Step step;
            step.step_id = "external-provider-step";
            step.contract_id = "test.target";
            plan.steps.push_back(step);
            return plan;
        });
        service.bridge().register_route(0x7012, "test.alias", "invoke");
        auto result =
            service.bridge().bridge(make_packet(0x7012, R"({"method":"external_plan","message":"borrowed"})"));
        CHECK(check_output(result, "external_plan", "test.target"));
        CHECK(alias_log.calls.empty());
        CHECK(target_log.calls.size() == 1);
        CHECK(check_invocation(target_log, 0, "external_plan", {{"message", "borrowed"}}));
        return true;
    }

    bool unknown_route_does_not_invoke_a_contract()
    {
        EventBus bus;
        OutputManager output;
        InvocationLog log;
        RuntimeKernelService service(bus, output);
        register_recording_contract(service.dispatcher(), "test.recording", log);
        auto result = service.bridge().bridge(make_packet(0x7013, R"({"method":"unrouted"})"));
        CHECK(!result);
        CHECK(result.error().message.find("unknown opcode") != std::string::npos);
        CHECK(log.calls.empty());
        return true;
    }

    bool unknown_contract_fails_through_kernel_and_bridge()
    {
        EventBus bus;
        OutputManager output;
        InvocationLog log;
        RuntimeKernelService service(bus, output);
        register_recording_contract(service.dispatcher(), "test.recording", log);
        RuntimeRequest request;
        request.contract_id = "test.missing";
        request.input = ContractInput::method_only("invoke");
        auto direct_result = service.kernel().execute(request);
        CHECK(!direct_result);
        CHECK(direct_result.error().message.find("contract not registered: test.missing") != std::string::npos);
        service.bridge().register_route(0x7014, "test.missing", "invoke");
        auto packet_result = service.bridge().bridge(make_packet(0x7014, R"({"method":"invoke"})"));
        CHECK(!packet_result);
        CHECK(packet_result.error().message == direct_result.error().message);
        CHECK(log.calls.empty());
        return true;
    }

    bool invalid_payload_does_not_invoke_a_contract()
    {
        EventBus bus;
        OutputManager output;
        InvocationLog log;
        RuntimeKernelService service(bus, output);
        register_recording_contract(service.dispatcher(), "test.recording", log);
        service.bridge().register_route(0x7015, "test.recording", "invoke");
        auto missing_method = service.bridge().bridge(make_packet(0x7015, R"({"message":"missing method"})"));
        CHECK(!missing_method);
        CHECK(missing_method.error().message.find("payload missing 'method' field") != std::string::npos);
        auto numeric_method = service.bridge().bridge(make_packet(0x7015, R"({"method":42})"));
        CHECK(!numeric_method);
        CHECK(numeric_method.error().message.find("method value must be a string") != std::string::npos);
        CHECK(log.calls.empty());
        auto valid = service.bridge().bridge(make_packet(0x7015, R"({"method":"valid_after_error","message":"ok"})"));
        CHECK(check_output(valid, "valid_after_error", "test.recording"));
        CHECK(log.calls.size() == 1);
        CHECK(check_invocation(log, 0, "valid_after_error", {{"message", "ok"}}));
        return true;
    }

} // namespace

int main()
{
    const struct
    {
        const char* name;
        bool (*run)();
    } tests[] = {
        {"owned graph executes kernel and bridge", owned_graph_executes_kernel_and_bridge},
        {"single and repeated executions record only correlated outputs",
         single_and_repeated_execution_record_only_correlated_outputs},
        {"completed business failure records the returned error outcome",
         completed_business_failure_records_the_returned_error_outcome},
        {"lifecycle preserves composed graph", lifecycle_preserves_the_composed_graph},
        {"borrowed graph uses external dispatcher and resolver", borrowed_graph_uses_external_dispatcher_and_resolver},
        {"unknown route does not invoke contract", unknown_route_does_not_invoke_a_contract},
        {"unknown contract fails through kernel and bridge", unknown_contract_fails_through_kernel_and_bridge},
        {"invalid payload does not invoke contract", invalid_payload_does_not_invoke_a_contract}};
    int failures = 0;
    for (const auto& test : tests)
    {
        std::printf("TEST %s ... ", test.name);
        const bool passed = test.run();
        std::printf("%s\n", passed ? "PASS" : "FAIL");
        failures += passed ? 0 : 1;
    }
    return failures == 0 ? 0 : 1;
}
