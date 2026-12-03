// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
// Trusted experimental in-process embedding; this is not a binary plugin ABI.

#include <core/runtime/contract_interface.hpp>
#include <core/runtime/runtime_kernel_service.hpp>
#include <core/runtime/telemetry.hpp>

#include <cstdio>
#include <cstdint>
#include <iostream>
#include <memory>
#include <string>

namespace {

    using namespace smo::runtime;

    std::string json_string(const std::string& value)
    {
        constexpr char hex[] = "0123456789abcdef";
        std::string result = "\"";
        for (char character : value)
        {
            const auto byte = static_cast<unsigned char>(character);
            if (character == '"' || character == '\\')
            {
                result += '\\';
                result += character;
            }
            else if (byte < 0x20)
            {
                result += "\\u00";
                result += hex[byte >> 4];
                result += hex[byte & 0x0f];
            }
            else
            {
                result += character;
            }
        }
        result += '"';
        return result;
    }

    class EchoContract final : public NativeContract
    {
    public:
        EchoContract(Telemetry& telemetry, uint64_t& calls)
            : NativeContract(make_metadata()), telemetry_(telemetry), calls_(calls)
        {
        }

        smo::Result<ContractResult> execute(const ContractInput& input, const RuntimeContext&) override
        {
            ++calls_;
            telemetry_.increment_counter("smo_demo_contract_calls_total");
            auto message = input.arguments.get<std::string>();
            if (!message)
                return message.error();
            return ContractResult::ok(message.value());
        }

    private:
        static ContractMetadata make_metadata()
        {
            ContractMetadata result;
            result.id = "demo.echo";
            result.name = "Embedded echo";
            result.version = "1.0.0";
            result.description = "Returns the supplied message";
            return result;
        }

        Telemetry& telemetry_;
        uint64_t& calls_;
    };

    void print_result(bool success, const std::string& contract_id, const std::string& execution_id,
                      const std::string& output, const std::string& diagnostic, uint64_t calls,
                      const Telemetry& telemetry)
    {
        std::cout << "{\"status\":" << json_string(success ? "success" : "error")
                  << ",\"contract_id\":" << json_string(contract_id)
                  << ",\"execution_id\":" << json_string(execution_id) << ",\"output\":" << json_string(output)
                  << ",\"contract_calls\":" << calls << ",\"metrics\":" << json_string(telemetry.metrics_snapshot())
                  << ",\"health\":" << telemetry.health_snapshot().to_json();
        if (!success)
            std::cout << ",\"diagnostic\":" << json_string(diagnostic);
        std::cout << "}\n";
    }

    void print_usage(FILE* stream)
    {
        std::fprintf(stream, "Usage: smo-runtime-embedding [--message TEXT] [--contract NAME]\n");
    }

} // namespace

int main(int argc, char** argv)
{
    std::string message = "hello from SMO";
    std::string contract_id = "demo.echo";
    for (int index = 1; index < argc; ++index)
    {
        const std::string option = argv[index];
        if (option == "--help")
        {
            print_usage(stdout);
            return 0;
        }
        if ((option != "--message" && option != "--contract") || index + 1 >= argc)
        {
            print_usage(stderr);
            return 2;
        }
        const std::string value = argv[++index];
        if (option == "--message")
            message = value;
        else
            contract_id = value;
    }

    EventBus bus;
    OutputManager output_manager;
    Telemetry telemetry;
    uint64_t contract_calls = 0;
    RuntimeKernelService service(bus, output_manager);
    telemetry.increment_counter("smo_demo_contract_calls_total", "", 0);
    service.dispatcher().register_contract("demo.echo", std::make_unique<EchoContract>(telemetry, contract_calls));
    // This reports only whether the local demo contract remains registered.
    telemetry.register_health_check("demo_contract_registered", [&service](std::string&) {
        return service.dispatcher().has_contract("demo.echo");
    });

    auto initialized = service.initialize();
    if (!initialized)
    {
        print_result(false, contract_id, "", "", initialized.error().message, contract_calls, telemetry);
        return 1;
    }

    RuntimeRequest request;
    request.contract_id = contract_id;
    request.input = ContractInput::with_string("echo", message);
    auto result = service.kernel().execute(request);
    service.shutdown();
    if (!result)
    {
        print_result(false, contract_id, "", "", result.error().message, contract_calls, telemetry);
        return 1;
    }
    if (!result.value().is_success() || !result.value().output)
    {
        print_result(false, contract_id, result.value().execution_id, "", "execution returned no successful output",
                     contract_calls, telemetry);
        return 1;
    }
    print_result(true, contract_id, result.value().execution_id, result.value().output->data, "", contract_calls,
                 telemetry);
    return 0;
}
