// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
// This consumer uses only headers and targets supplied by the installed package.
#include <core/runtime/contract_interface.hpp>
#include <core/runtime/runtime_kernel_service.hpp>
#include <core/runtime/telemetry.hpp>
#include <core/network/listener_bindings.hpp>

#include <iostream>
#include <memory>
#include <string>

namespace {

    using namespace smo::runtime;

    class ConsumerEcho final : public NativeContract
    {
    public:
        ConsumerEcho(Telemetry& telemetry, int& calls)
            : NativeContract(make_metadata()), telemetry_(telemetry), calls_(calls)
        {
        }

        smo::Result<ContractResult> execute(const ContractInput& input, const RuntimeContext&) override
        {
            ++calls_;
            telemetry_.increment_counter("consumer_contract_calls_total");
            auto message = input.arguments.get<std::string>();
            if (!message)
                return message.error();
            return ContractResult::ok(message.value());
        }

    private:
        static ContractMetadata make_metadata()
        {
            ContractMetadata metadata;
            metadata.id = "consumer.echo";
            metadata.name = "Installed package echo";
            metadata.version = "1.0.0";
            return metadata;
        }

        Telemetry& telemetry_;
        int& calls_;
    };

} // namespace

int main()
{
    EventBus bus;
    OutputManager output;
    Telemetry telemetry;
    int calls = 0;
    RuntimeKernelService service(bus, output);
    service.dispatcher().register_contract("consumer.echo", std::make_unique<ConsumerEcho>(telemetry, calls));
    telemetry.register_health_check("consumer_contract_registered", [&service](std::string&) {
        return service.dispatcher().has_contract("consumer.echo");
    });
    if (!service.initialize())
        return 1;
    RuntimeRequest request;
    request.contract_id = "consumer.echo";
    request.input = ContractInput::with_string("echo", "installed library execution");
    auto result = service.kernel().execute(request);
    const auto health = telemetry.health_snapshot();
    const auto metrics = telemetry.metrics_snapshot();
    service.shutdown();
    if (!result || !result.value().is_success() || !result.value().output ||
        result.value().output->data != "installed library execution" || result.value().execution_id.empty() ||
        calls != 1)
        return 2;
    if (!health.healthy || health.checks.size() != 1 || health.checks.front().name != "consumer_contract_registered" ||
        !health.checks.front().healthy || metrics.find("\nconsumer_contract_calls_total 1\n") == std::string::npos)
        return 3;
    smo::network::ListenerBindings bindings;
    if (!bindings.close() || bindings.udp() || bindings.tcp())
        return 4;
    const auto summary = output.get_summary();
    const auto all = output.drill_down({});
    OutputManager::DrillFilter filter;
    filter.contract_id = request.contract_id;
    filter.execution_id = result.value().execution_id;
    const auto correlated = output.drill_down(filter);
    if (output.result_count() != 1 || summary.total != 1 || summary.success != 1 || all.results.size() != 1 ||
        correlated.results.size() != 1 || correlated.results.front().status != "success")
        return 5;
    std::cout << result.value().output->data << '\n' << metrics << health.to_json() << '\n';
    return 0;
}
