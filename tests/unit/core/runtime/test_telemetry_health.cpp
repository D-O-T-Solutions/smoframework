// SPDX-License-Identifier: Apache-2.0
// SPDX-FileCopyrightText: 2026 Nguyen Duc Canh
// SPDX-FileCopyrightText: 2026 Distributed Offensive Technology Solutions
// Copyright (c) 2026 Nguyen Duc Canh
// Copyright (c) 2026 Distributed Offensive Technology Solutions
//
// Experimental health snapshots and legacy health compatibility.

#include <core/runtime/telemetry.hpp>

#include <cstdio>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <vector>

namespace {

    bool require(bool condition, const char* expression, int line)
    {
        if (!condition)
            std::printf("  line %d: %s\n", line, expression);
        return condition;
    }

#define REQUIRE(expression)                                                                                            \
    do                                                                                                                 \
    {                                                                                                                  \
        if (!require((expression), #expression, __LINE__))                                                             \
            return false;                                                                                              \
    } while (false)

    bool empty_snapshot_is_healthy()
    {
        smo::runtime::Telemetry telemetry;
        const auto snapshot = telemetry.health_snapshot();
        REQUIRE(snapshot.healthy);
        REQUIRE(snapshot.checks.empty());
        REQUIRE(snapshot.to_json() == "{\"healthy\":true,\"checks\":[]}");
        REQUIRE(telemetry.health_status() == "status=healthy\n");
        return true;
    }

    bool checks_are_evaluated_once_in_registration_order()
    {
        smo::runtime::Telemetry telemetry;
        std::vector<std::string> calls;
        telemetry.register_health_check("second-name", [&](std::string&) {
            calls.push_back("first");
            return true;
        });
        telemetry.register_health_check("first-name", [&](std::string& diagnostic) {
            calls.push_back("second");
            diagnostic = "private diagnostic must not be exported";
            return false;
        });
        telemetry.register_health_check("last", [&](std::string&) {
            calls.push_back("third");
            return true;
        });

        const auto snapshot = telemetry.health_snapshot();
        REQUIRE(!snapshot.healthy);
        REQUIRE((calls == std::vector<std::string>{"first", "second", "third"}));
        REQUIRE(snapshot.checks.size() == 3);
        REQUIRE(snapshot.checks[0].name == "second-name" && snapshot.checks[0].healthy);
        REQUIRE(snapshot.checks[1].name == "first-name" && !snapshot.checks[1].healthy);
        REQUIRE(snapshot.checks[2].name == "last" && snapshot.checks[2].healthy);
        const std::string expected = "{\"healthy\":false,\"checks\":["
                                     "{\"name\":\"second-name\",\"healthy\":true},"
                                     "{\"name\":\"first-name\",\"healthy\":false},"
                                     "{\"name\":\"last\",\"healthy\":true}]}";
        REQUIRE(snapshot.to_json() == expected);
        REQUIRE(snapshot.to_json() == expected);
        REQUIRE(calls.size() == 3); // Rendering does not re-evaluate checks.
        return true;
    }

    bool callback_exceptions_are_unhealthy_and_do_not_stop_other_checks()
    {
        smo::runtime::Telemetry telemetry;
        int calls = 0;
        telemetry.register_health_check("throws", [&](std::string&) -> bool {
            ++calls;
            throw std::runtime_error("sensitive exception message");
        });
        telemetry.register_health_check("nonstandard", [&](std::string&) -> bool {
            ++calls;
            throw 7;
        });
        telemetry.register_health_check("after", [&](std::string&) {
            ++calls;
            return true;
        });
        const auto snapshot = telemetry.health_snapshot();
        REQUIRE(calls == 3);
        REQUIRE(!snapshot.healthy);
        REQUIRE(snapshot.checks.size() == 3);
        REQUIRE(!snapshot.checks[0].healthy && !snapshot.checks[1].healthy && snapshot.checks[2].healthy);
        REQUIRE(snapshot.to_json() == "{\"healthy\":false,\"checks\":["
                                      "{\"name\":\"throws\",\"healthy\":false},"
                                      "{\"name\":\"nonstandard\",\"healthy\":false},"
                                      "{\"name\":\"after\",\"healthy\":true}]}");
        return true;
    }

    bool json_escapes_names_and_control_characters()
    {
        smo::runtime::Telemetry telemetry;
        std::string name = "quote\"slash\\";
        for (int character = 0; character < 32; ++character)
            name += static_cast<char>(character);
        telemetry.register_health_check(name, [](std::string&) { return true; });
        const auto snapshot = telemetry.health_snapshot();
        REQUIRE(snapshot.checks[0].name == name); // The value keeps the original name.
        REQUIRE(snapshot.to_json() == "{\"healthy\":true,\"checks\":[{\"name\":\"quote\\\"slash\\\\"
                                      "\\u0000\\u0001\\u0002\\u0003\\u0004\\u0005\\u0006\\u0007"
                                      "\\u0008\\u0009\\u000a\\u000b\\u000c\\u000d\\u000e\\u000f"
                                      "\\u0010\\u0011\\u0012\\u0013\\u0014\\u0015\\u0016\\u0017"
                                      "\\u0018\\u0019\\u001a\\u001b\\u001c\\u001d\\u001e\\u001f"
                                      "\",\"healthy\":true}]}");
        return true;
    }

    bool legacy_health_methods_keep_plaintext_and_map_semantics()
    {
        smo::runtime::Telemetry healthy;
        healthy.register_health_check("ready", [](std::string&) { return true; });
        REQUIRE(healthy.health_status() == "status=healthy\nready=ok\n");

        smo::runtime::Telemetry unhealthy;
        unhealthy.register_health_check("ready", [](std::string&) { return false; });
        REQUIRE(unhealthy.health_status() == "status=unhealthy\nready=fail\n");
        std::unordered_map<std::string, bool> results{{"existing", true}};
        REQUIRE(!unhealthy.run_health_checks(results));
        REQUIRE(results.size() == 2 && results.at("existing") && !results.at("ready"));
        return true;
    }

} // namespace

int main()
{
    const struct Test
    {
        const char* name;
        bool (*run)();
    } tests[] = {
        {"empty snapshot", empty_snapshot_is_healthy},
        {"check order and exactly-once evaluation", checks_are_evaluated_once_in_registration_order},
        {"callback exceptions", callback_exceptions_are_unhealthy_and_do_not_stop_other_checks},
        {"JSON escaping", json_escapes_names_and_control_characters},
        {"legacy compatibility", legacy_health_methods_keep_plaintext_and_map_semantics},
    };

    int failures = 0;
    for (const auto& test : tests)
    {
        const bool passed = test.run();
        std::printf("%s: %s\n", test.name, passed ? "PASS" : "FAIL");
        if (!passed)
            ++failures;
    }
    return failures == 0 ? 0 : 1;
}
