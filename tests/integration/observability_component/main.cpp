// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
// Link the real observability adapter without daemon/domain libraries.
// This component check opens no listener and makes no OTLP delivery claim.

#include <core/observability/http_server.hpp>
#include <core/observability/metrics_server.hpp>
#include <core/observability/otlp_exporter.hpp>
#include <core/runtime/telemetry.hpp>

#include <iostream>
#include <stdexcept>
#include <string>

namespace {

    void require(bool condition, const char* message)
    {
        if (!condition)
            throw std::runtime_error(message);
    }

} // namespace

int main()
{
    try
    {
        smo::runtime::Telemetry telemetry;
        telemetry.increment_counter("component_requests_total");
        require(telemetry.metrics_snapshot().find("\ncomponent_requests_total 1\n") != std::string::npos,
                "real telemetry counter missing from snapshot");
        telemetry.register_health_check("component", [](std::string&) { return false; });
        const auto health = telemetry.health_snapshot();
        require(!health.healthy && health.checks.size() == 1 && health.checks.front().name == "component" &&
                    !health.checks.front().healthy,
                "real telemetry health snapshot did not evaluate the named check");

        smo::observability::MetricsServer metrics(telemetry);
        require(!metrics.is_running(), "metrics adapter unexpectedly running before start");
        metrics.stop();
        metrics.stop();
        require(!metrics.is_running(), "stopped metrics adapter reports running");

        smo::observability::HttpServer::HttpResponse response;
        response.status_code = 503;
        response.status_text = "Service Unavailable";
        response.content_type = "application/json";
        response.body = health.to_json();
        const auto expected = "HTTP/1.1 503 Service Unavailable\r\nContent-Type: application/json\r\nContent-Length: " +
                              std::to_string(response.body.size()) + "\r\nConnection: close\r\n\r\n" + response.body;
        require(response.to_string() == expected, "actual HTTP response serialization changed");

        smo::observability::OtlpExporter exporter(smo::observability::OtlpExporter::Config{});
        require(!exporter.is_running(), "OTLP adapter unexpectedly running before start");
        const auto stats = exporter.get_stats();
        require(stats.spans_exported == 0 && stats.spans_dropped == 0 && stats.export_failures == 0 &&
                    stats.last_export_ns == 0,
                "new stopped OTLP adapter has unexpected statistics");
        exporter.stop();
        exporter.stop();
        require(!exporter.is_running(), "stopped OTLP adapter reports running");

        std::cout << "Observability component: real telemetry, HTTP response and stopped adapters passed\n";
        return 0;
    }
    catch (const std::exception& error)
    {
        std::cerr << "Observability component failed: " << error.what() << '\n';
        return 1;
    }
}
