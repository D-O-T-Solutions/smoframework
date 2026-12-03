#include "telemetry.hpp"

#include <sstream>
#include <iomanip>
#include <random>
#include <chrono>
#include <algorithm>
#include <cstdio>

namespace smo::runtime {

    // ── Metrics ─────────────────────────────────────────────────────────────
    void Telemetry::increment_counter(const std::string& name, const std::string& labels, int64_t delta)
    {
        std::string key = name + (labels.empty() ? "" : "{" + labels + "}");
        counters_[key].value += delta;
        counters_[key].labels = labels;
    }

    void Telemetry::set_gauge(const std::string& name, double value, const std::string& labels)
    {
        std::string key = name + (labels.empty() ? "" : "{" + labels + "}");
        gauges_[key].value = value;
        gauges_[key].labels = labels;
    }

    void Telemetry::record_histogram(const std::string& name, double value, const std::string& labels)
    {
        std::string key = name + (labels.empty() ? "" : "{" + labels + "}");
        auto& hist = histograms_[key];
        std::lock_guard<std::mutex> lock(hist.mutex);
        hist.observations.push_back(value);
        hist.labels = labels;
    }

    // ── Distributed Tracing ─────────────────────────────────────────────────
    std::string Telemetry::generate_trace_id()
    {
        static std::random_device rd;
        static std::mt19937_64 gen(rd());
        static std::uniform_int_distribution<uint64_t> dist;

        uint64_t high = dist(gen);
        uint64_t low = dist(gen);

        std::ostringstream oss;
        oss << std::hex << std::setw(16) << std::setfill('0') << high << std::setw(16) << std::setfill('0') << low;
        return oss.str();
    }

    void Telemetry::start_span(const std::string& operation_name, const std::string& trace_id,
                               const std::string& parent_span_id)
    {
        std::string span_id = generate_trace_id().substr(0, 16);

        Span span;
        span.span_id = span_id;
        span.trace_id = trace_id.empty() ? generate_trace_id() : trace_id;
        span.parent_span_id = parent_span_id;
        span.operation_name = operation_name;
        span.start_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count();

        std::lock_guard<std::mutex> lock(spans_mutex_);
        spans_[span_id] = std::move(span);
    }

    void Telemetry::end_span(const std::string& span_id, const std::string& status)
    {
        int64_t end_ns =
            std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch())
                .count();

        std::lock_guard<std::mutex> lock(spans_mutex_);
        auto it = spans_.find(span_id);
        if (it != spans_.end())
        {
            it->second.end_ns = end_ns;
            it->second.status = status;

            // EventBus integration removed to avoid circular dependency
            // Spans are exported via get_completed_spans() for OTLP
        }
    }

    std::vector<std::string> Telemetry::active_spans() const
    {
        std::lock_guard<std::mutex> lock(spans_mutex_);
        std::vector<std::string> ids;
        for (const auto& [id, span] : spans_)
        {
            if (span.end_ns == 0)
                ids.push_back(span.span_id);
        }
        return ids;
    }

    std::vector<Span> Telemetry::get_completed_spans()
    {
        std::lock_guard<std::mutex> lock(spans_mutex_);
        std::vector<Span> completed;
        for (auto it = spans_.begin(); it != spans_.end();)
        {
            if (it->second.end_ns > 0)
            {
                completed.push_back(it->second);
                it = spans_.erase(it);
            }
            else
            {
                ++it;
            }
        }
        return completed;
    }

    void Telemetry::export_spans_to_otlp()
    {
        // OTLP export is handled externally by the OTLP exporter service
        // which calls get_completed_spans() and exports them.
        // This method is a no-op to avoid circular dependencies.
    }

    // ── Health Endpoint ─────────────────────────────────────────────────────
    namespace {

        std::string health_json_string(const std::string& value)
        {
            constexpr char hex[] = "0123456789abcdef";
            std::string escaped = "\"";
            for (char character : value)
            {
                const auto byte = static_cast<unsigned char>(character);
                if (character == '"' || character == '\\')
                {
                    escaped += '\\';
                    escaped += character;
                }
                else if (byte < 0x20)
                {
                    escaped += "\\u00";
                    escaped += hex[byte >> 4];
                    escaped += hex[byte & 0x0f];
                }
                else
                {
                    escaped += character;
                }
            }
            escaped += '"';
            return escaped;
        }

    } // namespace

    std::string HealthSnapshot::to_json() const
    {
        std::string json = healthy ? "{\"healthy\":true,\"checks\":[" : "{\"healthy\":false,\"checks\":[";
        bool first = true;
        for (const auto& check : checks)
        {
            if (!first)
                json += ',';
            first = false;
            json += "{\"name\":" + health_json_string(check.name);
            json += check.healthy ? ",\"healthy\":true}" : ",\"healthy\":false}";
        }
        json += "]}";
        return json;
    }

    void Telemetry::register_health_check(const std::string& name, HealthCheck check)
    {
        health_checks_.push_back({name, std::move(check)});
    }

    HealthSnapshot Telemetry::health_snapshot() const
    {
        HealthSnapshot snapshot;
        snapshot.checks.reserve(health_checks_.size());
        for (const auto& entry : health_checks_)
        {
            bool healthy = false;
            try
            {
                std::string error_msg;
                healthy = entry.check(error_msg);
            }
            catch (...)
            {
                // Only check identity and outcome belong in the public snapshot.
            }
            snapshot.checks.push_back({entry.name, healthy});
            snapshot.healthy = snapshot.healthy && healthy;
        }
        return snapshot;
    }

    bool Telemetry::run_health_checks(std::unordered_map<std::string, bool>& results) const
    {
        bool all_healthy = true;
        for (const auto& entry : health_checks_)
        {
            std::string error_msg;
            bool healthy = entry.check(error_msg);
            results[entry.name] = healthy;
            if (!healthy)
                all_healthy = false;
        }
        return all_healthy;
    }

    std::string Telemetry::health_status() const
    {
        std::unordered_map<std::string, bool> results;
        bool healthy = run_health_checks(results);

        std::ostringstream oss;
        oss << "status=" << (healthy ? "healthy" : "unhealthy") << "\n";
        for (const auto& [name, healthy] : results)
        {
            oss << name << "=" << (healthy ? "ok" : "fail") << "\n";
        }
        return oss.str();
    }

    // ── Export ──────────────────────────────────────────────────────────────
    std::string Telemetry::metrics_snapshot() const
    {
        std::ostringstream oss;

        // Counters
        for (const auto& [name, counter] : counters_)
        {
            oss << "# HELP " << name << " Counter metric\n";
            oss << "# TYPE " << name << " counter\n";
            oss << name << " " << counter.value.load() << "\n";
        }

        // Gauges
        for (const auto& [name, gauge] : gauges_)
        {
            oss << "# HELP " << name << " Gauge metric\n";
            oss << "# TYPE " << name << " gauge\n";
            oss << name << " " << gauge.value.load() << "\n";
        }

        // Histograms (summary)
        for (const auto& [name, hist] : histograms_)
        {
            std::lock_guard<std::mutex> lock(hist.mutex);
            if (!hist.observations.empty())
            {
                double sum = 0;
                for (double v : hist.observations)
                    sum += v;
                double avg = sum / hist.observations.size();
                double min = *std::min_element(hist.observations.begin(), hist.observations.end());
                double max = *std::max_element(hist.observations.begin(), hist.observations.end());

                oss << "# HELP " << name << " Histogram metric\n";
                oss << "# TYPE " << name << " summary\n";
                oss << name << "_count " << hist.observations.size() << "\n";
                oss << name << "_sum " << sum << "\n";
                oss << name << "_avg " << avg << "\n";
                oss << name << "_min " << min << "\n";
                oss << name << "_max " << max << "\n";
            }
        }

        return oss.str();
    }

    std::string Telemetry::export_prometheus() const
    {
        return metrics_snapshot();
    }

} // namespace smo::runtime
