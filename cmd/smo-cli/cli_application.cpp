#include "cli_application.hpp"
#include "cli_context.hpp"
#include "intent_parser.hpp"
#include "core/genesis/genesis.hpp"
#include "core/governance/governance.hpp"
#include "core/genesis/recovery_engine.hpp"
#include "core/enroll/join_token.hpp"
#include "core/enroll/auto_enroll.hpp"
#include "core/mesh/mesh_resolver.hpp"
#include "core/authority/authority.hpp"
#include "core/opcode/opcode.h"

#include <providers/suite1_classical/suite1_classical_provider.hpp>
#include <providers/suite2_modern/suite2_modern_provider.hpp>
#include <providers/suite3_purepqc/suite3_purepqc_provider.hpp>

#include <core/crypto/registry.hpp>
#include <core/crypto/recovery_crypto.hpp>
#include <core/crypto/kdf/argon2id.hpp>
#include <core/crypto/suite.hpp>

#include <iostream>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <algorithm>
#include "tooling/platform/line_editor.hpp"
#include <signal.h>
#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#include <pwd.h>
#endif
#include <filesystem>
#include <cstdlib>

#include <array>
#include <random>
#include <memory>
#include <vector>
#include <chrono>
#include <cstring>
#include <cmath>
#include <cerrno>
#include <cctype>

namespace smo {

    class CLIApplication::Impl
    {
    public:
        CLIContextManager context_;
        std::unique_ptr<IntentParser> parser_;
        bool running_ = true;
        bool interactive_ = false;

        static constexpr const char* kCommands_[] = {
            "ls",     "cd",       "pwd",        "info",     "exec",    "ping",       "ps",      "kill",   "top",
            "deploy", "undeploy", "status",     "history",  "trace",   "select",     "use",     "policy", "control",
            "mesh",   "genesis",  "governance", "recovery", "connect", "disconnect", "context", "help",   "exit",
            "quit",   "clear",    "get",        "put",      "sync",    "cat",        "echo",    "touch",  "mkdir",
            "rm",     "cp",       "mv",         "stat",     nullptr};

        Impl() { parser_ = std::make_unique<IntentParser>(); }

        static int current_process_id()
        {
#ifdef _WIN32
            return _getpid();
#else
            return static_cast<int>(getpid());
#endif
        }

        Result<void> init(const std::string& data_dir)
        {
            return context_.initialize(data_dir);
        }

        // ---- REPL ----
        Result<int> run_repl()
        {
            std::vector<std::string> commands;
            for (const char* command : kCommands_)
                if (command)
                    commands.emplace_back(command);
            console::LineEditor editor(std::move(commands));
            const char* home = std::getenv("HOME");
#ifdef _WIN32
            if (!home || !*home)
                home = std::getenv("USERPROFILE");
#endif
            std::filesystem::path hist_file;
            if (home && *home)
            {
                hist_file = std::filesystem::path(home) / ".smo_history";
                const auto error = editor.history().load(hist_file);
                if (error && error != std::errc::no_such_file_or_directory)
                    std::cerr << "History: " << error.message() << '\n';
            }
            int exit_code = 0;

            std::cout << "\n"
                      << "  ╔══════════════════════════════════════╗\n"
                      << "  ║    SMO Interactive Shell v0.1        ║\n"
                      << "  ║    Type 'help' for commands          ║\n"
                      << "  ║    Type 'exit'  or Ctrl-D to quit    ║\n"
                      << "  ╚══════════════════════════════════════╝\n"
                      << std::endl;

            interactive_ = true;

            while (running_)
            {
                std::string prompt = context_.get_prompt();
                auto line = editor.read_line(prompt);
                if (line.status == console::ReadStatus::interrupted)
                    continue;
                if (line.status == console::ReadStatus::error)
                {
                    std::cerr << "Input: " << line.error.message() << '\n';
                    exit_code = 1;
                    break;
                }
                if (line.status == console::ReadStatus::terminated)
                {
                    exit_code = 128 + line.signal;
                    break;
                }
                if (line.status == console::ReadStatus::eof)
                    break;
                std::string input = std::move(line.line);

                if (input.empty())
                    continue;

                editor.history().add(input);
                context_.add_history(input);

                if (input == "exit" || input == "quit")
                    break;
                if (input == "clear")
                {
#ifdef _WIN32
                    (void)std::system("cls");
#else
                    (void)std::system("clear");
#endif
                    continue;
                }

                auto parse_result = parser_->parse(input);
                if (!parse_result)
                {
                    std::cerr << "Error: " << parse_result.error().message << "\n";
                    continue;
                }

                auto& intent = parse_result.value().intent;
                auto result = execute_intent(intent);
                if (!result)
                {
                    std::cerr << "Error: " << result.error().message << "\n";
                }
            }

            if (!hist_file.empty())
                if (const auto error = editor.history().save(hist_file))
                    std::cerr << "History: " << error.message() << '\n';

            std::cout << "Bye." << std::endl;
            return exit_code;
        }

        Result<int> run_command(const std::vector<std::string>& args)
        {
            if (args.empty())
                return 1;

            std::string cmd_line;
            for (size_t i = 0; i < args.size(); ++i)
            {
                if (i > 0)
                    cmd_line += ' ';
                cmd_line += args[i];
            }
            context_.add_history(cmd_line);

            auto result = parser_->parse(args);
            if (!result)
            {
                std::cerr << "Parse error: " << result.error().message << "\n";
                return 1;
            }

            return execute_intent(result.value().intent);
        }

    private:
        Result<int> execute_intent(const Intent& intent)
        {
            switch (intent.type)
            {
            case IntentType::Help:
                return handle_help(intent);
            case IntentType::Exit:
                return 0;
            case IntentType::Select:
                return handle_select(intent);
            case IntentType::Execute:
                return handle_exec(intent);
            case IntentType::Transfer:
                return handle_transfer(intent);
            case IntentType::Filesystem:
                return handle_filesystem(intent);
            case IntentType::Process:
                return handle_process(intent);
            case IntentType::Deploy:
                return handle_deploy(intent);
            case IntentType::Undeploy:
                return handle_undeploy(intent);
            case IntentType::Status:
                return handle_status(intent);
            case IntentType::Policy:
                return handle_policy(intent);
            case IntentType::Control:
                return handle_control(intent);
            case IntentType::Context:
                return handle_context(intent);
            case IntentType::Mesh:
                return handle_mesh(intent);
            case IntentType::Genesis:
                return handle_genesis(intent);
            case IntentType::Governance:
                return handle_governance(intent);
            case IntentType::Recovery:
                return handle_recovery(intent);
            case IntentType::Connect:
                return handle_connect(intent);
            case IntentType::Disconnect:
                return handle_disconnect(intent);
            case IntentType::Discover:
                return handle_discover(intent);
            case IntentType::Export:
                return handle_export(intent);
            case IntentType::Session:
                return handle_session(intent);
            case IntentType::History:
                return handle_history(intent);
            case IntentType::Trace:
                return handle_trace(intent);
            case IntentType::Trust:
                return handle_trust(intent);
            default:
                std::cerr << "Unknown intent type: " << (int)intent.type << "\n";
                return 1;
            }
        }

        // ---- Command implementations ----

        Result<int> handle_help(const Intent& intent)
        {
            if (intent.flags.count("command"))
            {
                std::cout << parser_->generate_usage(intent.flags.at("command"));
            }
            else
            {
                std::cout << parser_->generate_help();
            }
            return 0;
        }

        // ---- Per-command --help ----

        bool wants_help(const Intent& intent) const
        {
            return intent.flags.count("help") != 0;
        }

        std::string command_help(const std::string& cmd) const
        {
            if (cmd == "exec")
                return "Usage: exec <command> [args...] [--timeout MS]\n"
                       "  Execute a command on the connected node over a secure session.\n\n"
                       "Flags:\n"
                       "  --timeout MS    Command timeout in milliseconds\n";
            if (cmd == "deploy")
                return "Usage: deploy <contract_name> [--version V] [--publisher P] [--description D] "
                       "[--entry-point E]\n"
                       "  Deploy a contract to the connected node.\n\n"
                       "Flags:\n"
                       "  --version V      Contract version\n"
                       "  --publisher P    Publisher identity\n"
                       "  --description D  Human-readable description\n"
                       "  --entry-point E  Entry point name\n";
            if (cmd == "undeploy")
                return "Usage: undeploy <contract_id> [--force]\n"
                       "  Remove a deployed contract from the connected node.\n";
            if (cmd == "status")
                return "Usage:\n"
                       "  status                Show current context (mesh, selection, control, scope, session)\n"
                       "  status <contract_id>  Show contract lifecycle status on the connected node\n";
            if (cmd == "policy")
                return "Usage: policy [list|show <name>|preset <name>]\n"
                       "  list            List available policy presets\n"
                       "  show <name>     Show preset details (default|enterprise|emergency)\n"
                       "  preset <name>   Apply a preset to the execution context\n";
            if (cmd == "trace")
                return "Usage: trace <contract_id> [--detail]\n"
                       "  Show the deployment lifecycle trace for a contract on the connected node.\n";
            if (cmd == "ls")
                return "Usage: ls <path> [--recursive] [--long]\n  List directory contents.\n";
            if (cmd == "cat")
                return "Usage: cat <path>\n  Display file contents.\n";
            if (cmd == "mkdir")
                return "Usage: mkdir <path> [--parents] [--mode MODE]\n  Create a directory.\n";
            if (cmd == "rm")
                return "Usage: rm <path> [--recursive] [--force]\n  Remove a file or directory.\n";
            if (cmd == "cp")
                return "Usage: cp <src> <dst> [--recursive] [--preserve]\n  Copy a file or directory.\n";
            if (cmd == "mv")
                return "Usage: mv <src> <dst> [--force]\n  Move or rename a file or directory.\n";
            if (cmd == "touch")
                return "Usage: touch <path>\n  Create an empty file.\n";
            if (cmd == "echo")
                return "Usage: echo <text>\n  Print text to the output.\n";
            if (cmd == "pwd")
                return "Usage: pwd\n  Print the current working directory.\n";
            if (cmd == "cd")
                return "Usage: cd <path>\n  Change the current working directory.\n";
            if (cmd == "stat")
                return "Usage: stat <path>\n  Show file or directory status.\n";
            if (cmd == "ps")
                return "Usage: ps [--user USER] [--all]\n  List local processes.\n";
            if (cmd == "kill")
                return "Usage: kill <pid> [--signal SIG] [--force]\n  Send a signal to a process.\n";
            if (cmd == "top")
                return "Usage: top [--delay MS] [--sort FIELD]\n  Show a process snapshot sorted by CPU ticks.\n";
            if (cmd == "get")
                return "Usage: get <remote> <local>\n  Fetch a file from the connected node to the local node.\n";
            if (cmd == "put")
                return "Usage: put <local> <remote>\n  Copy a local file to the connected node.\n";
            if (cmd == "sync")
                return "Usage: sync <local> <remote> [--dry-run]\n  Mirror a local directory tree to the connected "
                       "node.\n";
            if (cmd == "discover")
                return "Usage: discover [--live]\n"
                       "  Discover mesh peers and bootstrap endpoints.\n"
                       "  --live    Query the connected node's liveness over the secure session.\n";
            if (cmd == "export")
                return "Usage:\n"
                       "  export --context --file <path>\n"
                       "  export --mesh <name> --file <path>\n";
            if (cmd == "recovery")
                return "Usage:\n"
                       "  recovery restore [--passphrase PHRASE]\n"
                       "    Start soft recovery (quorum exists)\n"
                       "  recovery force --passphrase PHRASE\n"
                       "    Force hard recovery (invalidate all certs)\n"
                       "  recovery status\n"
                       "    Show recovery status\n"
                       "  recovery split --threshold M --shares N --output FILE --mesh ID --passphrases P1,P2,...\n"
                       "    Split root key into M-of-N Shamir shares\n"
                       "  recovery combine --input SHARE1.pkg SHARE2.pkg ... --output root.key --passphrases "
                       "1:P1,2:P2,...\n"
                       "    Combine M shares to recover root key\n\n"
                       "Split flags:\n"
                       "  --threshold M      Minimum shares to recover (M)\n"
                       "  --shares N         Total shares to generate (N)\n"
                       "  --output FILE      Output recovery package file\n"
                       "  --mesh ID          Mesh ID\n"
                       "  --passphrases P1,P2,...  Comma-separated passphrases for each shareholder\n\n"
                       "Combine flags:\n"
                       "  --input FILE1 FILE2...  Input share package files\n"
                       "  --output FILE      Output root private key file\n"
                       "  --passphrases I1:P1,I2:P2...  Shareholder index:passphrase pairs\n";
            return "Usage:\n"
                   "  governance propose <action> [--tier membership|constitution]\n"
                   "  governance list\n"
                   "  governance status\n";
            return parser_->generate_usage(cmd);
        }

        Result<int> handle_select(const Intent& intent)
        {
            SelectionContext sel;
            sel.node_names = intent.node_names;
            sel.node_ids = intent.node_ids;
            sel.roles = intent.roles;
            sel.tags = intent.tags;
            sel.where_expression = intent.where_expression;
            sel.mesh_name = intent.mesh_filter;
            sel.os_filter = intent.os_filter;
            sel.arch_filter = intent.arch_filter;
            sel.version_filter = intent.version_filter;

            if (intent.trust_min)
                sel.trust_min = std::stof(intent.trust_min.value());
            if (intent.trust_max)
                sel.trust_max = std::stof(intent.trust_max.value());

            if (intent.flags.count("clear"))
            {
                context_.clear_selection();
                std::cout << "Selection cleared.\n";
                return 0;
            }

            sel.is_active = true;
            auto res = context_.set_selection(sel);
            if (!res)
                return 1;

            if (intent.save_selection && !intent.selection_name.empty())
            {
                context_.save_selection(intent.selection_name);
                std::cout << "Selection saved as '" << intent.selection_name << "'.\n";
            }

            std::string sel_desc;
            if (!sel.node_names.empty())
                sel_desc = sel.node_names.front();
            else if (!sel.roles.empty())
                sel_desc = "role:" + sel.roles.front();
            else if (!sel.tags.empty())
                sel_desc = "tag:" + sel.tags.front();
            else
                sel_desc = "*";
            std::cout << "Selection active: " << sel_desc << " (" << (sel.roles.empty() ? "any" : sel.roles.front())
                      << ")"
                      << "\n";
            return 0;
        }

        Result<int> handle_exec(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("exec");
                return 0;
            }
            if (intent.args.empty())
            {
                std::cerr << "Usage: exec <command> [args...]\n";
                return 1;
            }

            std::string cmd = intent.args[0];
            for (size_t i = 1; i < intent.args.size(); ++i)
            {
                cmd += " " + intent.args[i];
            }

            if (context_.is_connected())
            {
                std::unordered_map<std::string, std::string> args;
                args["command"] = cmd;
                args["shell"] = "true";
                if (intent.flags.count("timeout"))
                    args["timeout_ns"] = intent.flags.at("timeout");
                auto net_res = context_.network_execute(context_.get_connected_node(), 0x2C, // PROCESS opcode
                                                        "exec", args);
                if (!net_res)
                {
                    std::cerr << "Error: " << net_res.error().message << "\n";
                    return 1;
                }
                std::cout << net_res.value() << "\n";
                return 0;
            }

            auto sel_result = context_.get_selection();
            if (!sel_result)
            {
                std::cerr << "No active selection. Use 'select' or 'connect' first.\n";
                return 1;
            }

            const auto& sel = sel_result.value();
            std::string scope_str = intent.scope.empty() ? "single" : intent.scope;
            std::cout << "[" << scope_str << " over " << sel.node_names.size() << " node(s)]"
                      << " $ " << cmd << "\n";
            std::cout << "(Exec requires an active session: use 'connect <host>:<port>' first)\n";
            return 1;
        }

        Result<int> handle_transfer(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("get") << "\n" << command_help("put") << "\n" << command_help("sync");
                return 0;
            }
            if (intent.args.size() < 2)
            {
                std::cerr << "Usage: put <local> <remote>\n"
                          << "       get <remote> <local>\n"
                          << "       sync <local> <remote>\n";
                return 1;
            }

            const std::string& op = intent.opcode;
            const std::string& a = intent.args[0];
            const std::string& b = intent.args[1];

            if (op == "sync")
            {
                if (!context_.is_connected())
                {
                    std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                    return 1;
                }
                namespace fs = std::filesystem;
                if (!fs::exists(a))
                {
                    std::cerr << "Error: local path does not exist: " << a << "\n";
                    return 1;
                }

                const bool dry_run = intent.flags.count("dry-run");
                size_t files_copied = 0;
                size_t dirs_created = 0;

                auto hex_encode = [](const std::string& content) {
                    std::ostringstream hex;
                    hex << std::hex << std::setfill('0');
                    for (unsigned char c : content)
                        hex << std::setw(2) << static_cast<int>(c);
                    return hex.str();
                };

                auto remote_path_for = [&](const fs::path& rel) {
                    std::string joined = b;
                    if (joined.back() != '/')
                        joined += "/";
                    joined += rel.generic_string();
                    return joined;
                };

                auto sync_one = [&](const fs::path& local, const fs::path& rel, bool is_dir) -> bool {
                    if (dry_run)
                    {
                        std::cout << "[sync] would " << (is_dir ? "mkdir " : "put ") << remote_path_for(rel) << "\n";
                        return true;
                    }
                    if (is_dir)
                    {
                        std::unordered_map<std::string, std::string> args;
                        args["path"] = remote_path_for(rel);
                        args["parents"] = "true";
                        auto net_res = context_.network_execute(
                            context_.get_connected_node(), static_cast<uint32_t>(smo::Opcode::FILE_OP), "mkdir", args);
                        if (!net_res)
                        {
                            std::cerr << "[sync] mkdir failed " << remote_path_for(rel) << ": "
                                      << net_res.error().message << "\n";
                            return false;
                        }
                        ++dirs_created;
                        return true;
                    }

                    std::ifstream in(local, std::ios::binary);
                    if (!in)
                    {
                        std::cerr << "[sync] cannot open " << local << "\n";
                        return false;
                    }
                    std::stringstream ss;
                    ss << in.rdbuf();
                    std::unordered_map<std::string, std::string> args;
                    args["path"] = remote_path_for(rel);
                    args["data"] = hex_encode(ss.str());
                    auto net_res = context_.network_execute(context_.get_connected_node(),
                                                            static_cast<uint32_t>(smo::Opcode::FILE_OP), "write", args);
                    if (!net_res)
                    {
                        std::cerr << "[sync] write failed " << remote_path_for(rel) << ": " << net_res.error().message
                                  << "\n";
                        return false;
                    }
                    ++files_copied;
                    return true;
                };

                std::function<bool(const fs::path&, const fs::path&)> walk;
                walk = [&](const fs::path& local, const fs::path& rel) -> bool {
                    if (fs::is_directory(local))
                    {
                        if (!sync_one(local, rel, true))
                            return false;
                        for (const auto& entry : fs::directory_iterator(local))
                        {
                            fs::path child_rel = rel.empty() ? entry.path().filename() : rel / entry.path().filename();
                            if (!walk(entry.path(), child_rel))
                                return false;
                        }
                        return true;
                    }
                    return sync_one(local, rel, false);
                };

                if (!walk(fs::path(a), fs::path()))
                {
                    std::cerr << "Error: sync failed\n";
                    return 1;
                }

                std::cout << "[session " << context_.get_connected_node() << "] sync " << a << " -> " << b << " ("
                          << files_copied << " files, " << dirs_created << " dirs" << (dry_run ? ", dry-run" : "")
                          << ")\n";
                return 0;
            }

            if (!context_.is_connected())
            {
                std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                return 1;
            }

            if (op == "put")
            {
                std::ifstream in(a, std::ios::binary);
                if (!in)
                {
                    std::cerr << "Error: cannot open local file: " << a << "\n";
                    return 1;
                }
                std::stringstream ss;
                ss << in.rdbuf();
                const std::string& content = ss.str();

                std::ostringstream hex;
                hex << std::hex << std::setfill('0');
                for (unsigned char c : content)
                {
                    hex << std::setw(2) << static_cast<int>(c);
                }

                std::unordered_map<std::string, std::string> args;
                args["path"] = b;
                args["data"] = hex.str();
                auto net_res = context_.network_execute(context_.get_connected_node(), 0x2B, "write", args);
                if (!net_res)
                {
                    std::cerr << "Error: " << net_res.error().message << "\n";
                    return 1;
                }
                std::cout << "[session " << context_.get_connected_node() << "] put " << a << " -> " << b << " ("
                          << content.size() << " bytes)\n";
                std::cout << net_res.value() << "\n";
                return 0;
            }

            if (op == "get")
            {
                std::unordered_map<std::string, std::string> args;
                args["path"] = a;
                auto net_res = context_.network_execute(context_.get_connected_node(), 0x2B, "read", args);
                if (!net_res)
                {
                    std::cerr << "Error: " << net_res.error().message << "\n";
                    return 1;
                }
                std::ofstream out(b, std::ios::binary | std::ios::trunc);
                if (!out)
                {
                    std::cerr << "Error: cannot open local file for write: " << b << "\n";
                    return 1;
                }
                out.write(net_res.value().data(), static_cast<std::streamsize>(net_res.value().size()));
                out.close();
                std::cout << "[session " << context_.get_connected_node() << "] get " << a << " -> " << b << " ("
                          << net_res.value().size() << " bytes)\n";
                return 0;
            }

            std::cerr << "Unknown transfer operation: " << op << "\n";
            std::cerr << "Supported: put <local> <remote>, get <remote> <local>, sync <local> <remote>\n";
            return 1;
        }

        Result<int> handle_filesystem(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help(intent.opcode);
                return 0;
            }
            if (context_.is_connected())
            {
                if (intent.opcode == "cd")
                {
                    return handle_local_filesystem(intent);
                }
                auto [method, args] = map_cli_to_contract(intent);
                auto net_res = context_.network_execute(context_.get_connected_node(), 0x2B, // FILE_OP opcode
                                                        method, args);
                if (!net_res)
                {
                    std::cerr << "Error: " << net_res.error().message << "\n";
                    return 1;
                }
                std::cout << net_res.value() << "\n";
                return 0;
            }
            else
            {
                // Local dispatch without an active session
                auto sel = context_.get_selection();
                if (sel)
                {
                    std::cerr << "Filesystem operation requires an active session for the selected nodes. "
                                 "Use 'connect <host>:<port>' first.\n";
                    return 1;
                }
                return handle_local_filesystem(intent);
            }
        }

        Result<int> handle_process(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help(intent.opcode);
                return 0;
            }
            if (context_.is_connected())
            {
                auto [method, args] = map_cli_to_contract(intent);
                auto net_res = context_.network_execute(context_.get_connected_node(), 0x2C, // PROCESS opcode
                                                        method, args);
                if (!net_res)
                {
                    std::cerr << "Error: " << net_res.error().message << "\n";
                    return 1;
                }
                std::cout << net_res.value() << "\n";
                return 0;
            }
            else
            {
                // Local dispatch without an active session
                auto sel = context_.get_selection();
                if (sel)
                {
                    std::cerr << "Process operation requires an active session for the selected nodes. "
                                 "Use 'connect <host>:<port>' first.\n";
                    return 1;
                }
                return handle_local_process(intent);
            }
        }

        Result<int> handle_deploy(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("deploy");
                return 0;
            }
            if (intent.args.empty())
            {
                std::cerr << "Usage: deploy <contract_name> [--version V] [--publisher P] [--description D] "
                             "[--entry-point E]\n";
                return 1;
            }
            if (!context_.is_connected())
            {
                std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                return 1;
            }

            std::unordered_map<std::string, std::string> args;
            args["name"] = intent.args[0];
            if (intent.flags.count("version"))
                args["version"] = intent.flags.at("version");
            if (intent.flags.count("publisher"))
                args["publisher"] = intent.flags.at("publisher");
            if (intent.flags.count("description"))
                args["description"] = intent.flags.at("description");
            if (intent.flags.count("entry-point"))
                args["entry_point"] = intent.flags.at("entry-point");

            auto net_res = context_.network_execute(context_.get_connected_node(),
                                                    static_cast<uint32_t>(smo::Opcode::CONTRACT_MGMT), "deploy", args);
            if (!net_res)
            {
                std::cerr << "Error: " << net_res.error().message << "\n";
                return 1;
            }
            std::cout << "[session " << context_.get_connected_node() << "] deploy " << intent.args[0] << "\n";
            std::cout << net_res.value() << "\n";
            return 0;
        }

        Result<int> handle_undeploy(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("undeploy");
                return 0;
            }
            if (intent.args.empty())
            {
                std::cerr << "Usage: undeploy <contract_id>\n";
                return 1;
            }
            if (!context_.is_connected())
            {
                std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                return 1;
            }

            std::unordered_map<std::string, std::string> args;
            args["contract_id"] = intent.args[0];

            auto net_res = context_.network_execute(
                context_.get_connected_node(), static_cast<uint32_t>(smo::Opcode::CONTRACT_MGMT), "undeploy", args);
            if (!net_res)
            {
                std::cerr << "Error: " << net_res.error().message << "\n";
                return 1;
            }
            std::cout << "[session " << context_.get_connected_node() << "] undeploy " << intent.args[0] << "\n";
            std::cout << net_res.value() << "\n";
            return 0;
        }

        Result<int> handle_status(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("status");
                return 0;
            }
            if (intent.args.empty())
            {
                std::cout << "Context status:\n";
                std::cout << "  Mesh:     "
                          << (context_.get_current_mesh() ? context_.get_current_mesh().value() : "(none)") << "\n";
                auto sel = context_.get_selection();
                if (sel)
                {
                    std::cout << "  Selection: active (" << sel.value().node_names.size() << " nodes)\n";
                }
                else
                {
                    std::cout << "  Selection: (none)\n";
                }
                std::cout << "  Control:  " << (int)context_.get_control_level() << "\n";
                std::cout << "  Scope:    " << (int)context_.get_scope() << "\n";
                std::cout << "  Timeout:  " << context_.get_timeout() << " ms\n";
                std::cout << "  Retry:    " << context_.get_retry() << "\n";
                if (context_.is_connected())
                {
                    std::cout << "  Session:  " << context_.get_connected_node() << "\n";
                }
            }
            else
            {
                if (!context_.is_connected())
                {
                    std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                    return 1;
                }
                std::unordered_map<std::string, std::string> args;
                args["contract_id"] = intent.args[0];
                auto net_res = context_.network_execute(
                    context_.get_connected_node(), static_cast<uint32_t>(smo::Opcode::CONTRACT_MGMT), "status", args);
                if (!net_res)
                {
                    std::cerr << "Error: " << net_res.error().message << "\n";
                    return 1;
                }
                std::cout << net_res.value() << "\n";
            }
            return 0;
        }

        Result<int> handle_policy(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("policy");
                return 0;
            }
            if (intent.flags.count("list"))
            {
                std::cout << "Available policies:\n";
                std::cout << "  - default (safe, single, 30s timeout)\n";
                std::cout << "  - enterprise (elevated, quorum, 60s)\n";
                std::cout << "  - emergency (emergency, mesh, 10s)\n";
                return 0;
            }
            if (intent.flags.count("show"))
            {
                std::string name = intent.flags.at("show");
                auto describe = [](const std::string& preset, ExecutionContext c, const char* desc) {
                    std::cout << "Policy: " << preset << "\n";
                    std::cout << "  Description: " << desc << "\n";
                    std::cout << "  Control:  " << (int)c.control << "\n";
                    std::cout << "  Scope:    " << (int)c.scope << "\n";
                    std::cout << "  Timeout:  " << c.timeout_ms << " ms\n";
                    std::cout << "  Retry:    " << c.retry_count << "\n";
                    std::cout << "  Dry-run:  " << (c.dry_run ? "true" : "false") << "\n";
                };
                if (name == "default")
                {
                    describe("default",
                             ExecutionContext{ControlLevel::Safe, ExecutionScope::Single, 30000, 3, false, ""},
                             "Read-only, no side effects");
                }
                else if (name == "enterprise")
                {
                    describe("enterprise",
                             ExecutionContext{ControlLevel::Normal, ExecutionScope::Quorum, 60000, 3, false, ""},
                             "Standard operations with quorum");
                }
                else if (name == "emergency")
                {
                    describe("emergency",
                             ExecutionContext{ControlLevel::Emergency, ExecutionScope::Mesh, 10000, 0, false, ""},
                             "Authority only, break glass");
                }
                else
                {
                    std::cerr << "Unknown policy: " << name << "\n";
                    std::cerr << "Available: default, enterprise, emergency\n";
                    return 1;
                }
                return 0;
            }
            if (intent.flags.count("preset"))
            {
                std::string preset = intent.flags.at("preset");
                ExecutionContext ctx = ExecutionContext{};
                auto exec_ctx = context_.get_execution_context();
                if (exec_ctx)
                    ctx = exec_ctx.value();
                if (preset == "default")
                {
                    ctx.control = ControlLevel::Safe;
                    ctx.scope = ExecutionScope::Single;
                    ctx.timeout_ms = 30000;
                }
                else if (preset == "enterprise")
                {
                    ctx.control = ControlLevel::Normal;
                    ctx.scope = ExecutionScope::Quorum;
                    ctx.timeout_ms = 60000;
                }
                else if (preset == "emergency")
                {
                    ctx.control = ControlLevel::Emergency;
                    ctx.scope = ExecutionScope::Mesh;
                    ctx.timeout_ms = 10000;
                }
                else
                {
                    std::cerr << "Unknown policy preset: " << preset << "\n";
                    return 1;
                }
                context_.set_execution_context(ctx);
                std::cout << "Applied policy: " << preset << "\n";
                return 0;
            }
            std::cout << "Policy management.\n";
            return 0;
        }

        Result<int> handle_control(const Intent& intent)
        {
            if (intent.flags.count("level"))
            {
                std::string l = intent.flags.at("level");
                if (l == "safe")
                    context_.set_control_level(ControlLevel::Safe);
                else if (l == "normal")
                    context_.set_control_level(ControlLevel::Normal);
                else if (l == "force")
                    context_.set_control_level(ControlLevel::Force);
                else if (l == "emergency")
                    context_.set_control_level(ControlLevel::Emergency);
                else
                {
                    std::cerr << "Invalid level\n";
                    return 1;
                }
            }
            if (intent.flags.count("scope"))
            {
                std::string s = intent.flags.at("scope");
                if (s == "single")
                    context_.set_scope(ExecutionScope::Single);
                else if (s == "mesh")
                    context_.set_scope(ExecutionScope::Mesh);
                else if (s == "quorum")
                    context_.set_scope(ExecutionScope::Quorum);
                else if (s == "witness")
                    context_.set_scope(ExecutionScope::Witness);
                else
                {
                    std::cerr << "Invalid scope\n";
                    return 1;
                }
            }
            if (intent.flags.count("timeout"))
            {
                context_.set_timeout(std::stoi(intent.flags.at("timeout")));
            }
            if (intent.flags.count("retry"))
            {
                context_.set_retry(std::stoi(intent.flags.at("retry")));
            }
            auto level_to_str = [](ControlLevel l) -> const char* {
                switch (l)
                {
                case ControlLevel::Safe:
                    return "safe";
                case ControlLevel::Normal:
                    return "normal";
                case ControlLevel::Elevated:
                    return "elevated";
                case ControlLevel::Force:
                    return "force";
                case ControlLevel::Emergency:
                    return "emergency";
                case ControlLevel::Privileged:
                    return "privileged";
                default:
                    return "unknown";
                }
            };
            auto scope_to_str = [](ExecutionScope s) -> const char* {
                switch (s)
                {
                case ExecutionScope::Single:
                    return "single";
                case ExecutionScope::Mesh:
                    return "mesh";
                case ExecutionScope::Cluster:
                    return "cluster";
                case ExecutionScope::Global:
                    return "global";
                case ExecutionScope::Quorum:
                    return "quorum";
                case ExecutionScope::Witness:
                    return "witness";
                default:
                    return "unknown";
                }
            };
            std::cout << "Control: level=" << level_to_str(context_.get_control_level())
                      << " scope=" << scope_to_str(context_.get_scope()) << " timeout=" << context_.get_timeout()
                      << "ms"
                      << " retry=" << context_.get_retry() << "\n";
            return 0;
        }

        Result<int> handle_context(const Intent& intent)
        {
            if (intent.flags.count("list"))
            {
                std::cout << "Current context:\n";
                return handle_status(Intent{IntentType::Status, "", {}, {}});
            }
            if (intent.flags.count("save"))
            {
                context_.save_execution_context(intent.flags.at("save"));
                std::cout << "Context saved.\n";
                return 0;
            }
            if (intent.flags.count("load"))
            {
                context_.load_execution_context(intent.flags.at("load"));
                std::cout << "Context loaded.\n";
                return 0;
            }
            if (intent.flags.count("clear"))
            {
                context_.clear_selection();
                context_.disconnect();
                std::cout << "Context cleared.\n";
                return 0;
            }
            return handle_status(Intent{IntentType::Status});
        }

        Result<int> handle_mesh(const Intent& intent)
        {
            std::string home = smo::mesh::smo_home();

            auto require_current = [&]() -> Result<std::string> {
                auto cur = context_.get_current_mesh();
                if (cur && !cur.value().empty())
                    return cur.value();
                std::string meshes_dir = home + "/meshes";
                std::vector<std::string> available;
                if (std::filesystem::is_directory(meshes_dir))
                {
                    for (const auto& entry : std::filesystem::directory_iterator(meshes_dir))
                    {
                        if (entry.is_directory())
                            available.push_back(entry.path().filename().string());
                    }
                }
                if (available.empty())
                {
                    return SMO_ERR_STORAGE(404, Info, NoRetry, None,
                                           "No meshes found. Create one:\n  smo mesh create <name>\n"
                                           "  smo-admin --mesh <name> create-mesh");
                }
                std::string msg = "No active mesh.\n\nAvailable meshes:\n";
                for (size_t i = 0; i < available.size(); ++i)
                {
                    msg += "  " + std::to_string(i + 1) + ". " + available[i] + "\n";
                }
                msg += "\nUse: smo mesh use <name>";
                return SMO_ERR_STORAGE(404, Info, NoRetry, None, msg);
            };

            if (intent.flags.count("list") || intent.flags.empty())
            {
                auto current_mesh = context_.get_current_mesh();
                std::string current_name = current_mesh ? current_mesh.value() : "";

                std::string meshes_dir = home + "/meshes";
                std::cout << "Meshes:\n";
                if (std::filesystem::is_directory(meshes_dir))
                {
                    for (const auto& entry : std::filesystem::directory_iterator(meshes_dir))
                    {
                        if (!entry.is_directory())
                            continue;
                        std::string name = entry.path().filename().string();
                        bool is_current = (name == current_name);

                        std::string role, mesh_id;
                        std::ifstream mf(entry.path().string() + "/mesh.json");
                        if (mf)
                        {
                            std::string line;
                            while (std::getline(mf, line))
                            {
                                auto rp = line.find("\"role\"");
                                if (rp != std::string::npos)
                                {
                                    auto c1 = line.find('"', rp + 7);
                                    if (c1 != std::string::npos)
                                    {
                                        auto c2 = line.find('"', c1 + 1);
                                        if (c2 != std::string::npos)
                                            role = line.substr(c1 + 1, c2 - c1 - 1);
                                    }
                                }
                                auto mp = line.find("\"mesh_id\"");
                                if (mp != std::string::npos)
                                {
                                    auto c1 = line.find('"', mp + 10);
                                    if (c1 != std::string::npos)
                                    {
                                        auto c2 = line.find('"', c1 + 1);
                                        if (c2 != std::string::npos)
                                            mesh_id = line.substr(c1 + 1, c2 - c1 - 1);
                                    }
                                }
                            }
                        }

                        std::cout << (is_current ? "  * " : "    ") << name;
                        if (!role.empty())
                            std::cout << " (" << role << ")";
                        if (!mesh_id.empty() && mesh_id != name)
                            std::cout << " [" << mesh_id.substr(0, 8) << "]";
                        std::cout << "\n";
                    }
                }
                else
                {
                    std::cout << "  (none)\n";
                }
                if (!current_name.empty())
                {
                    std::cout << "\nCurrent: " << current_name << "\n";
                }
                return 0;
            }
            if (intent.flags.count("use"))
            {
                std::string name = intent.flags.at("use");
                std::string mesh_dir = home + "/meshes/" + name;
                if (!std::filesystem::is_directory(mesh_dir))
                {
                    std::cerr << "Error: mesh '" << name << "' not found\n";
                    std::cerr << "  Available: smo mesh list\n";
                    return 1;
                }
                context_.set_mesh(name);
                std::cout << "Switched to mesh: " << name << "\n";
                return 0;
            }
            if (intent.flags.count("create"))
            {
                std::string name = intent.flags.at("create");
                std::string mesh_dir = home + "/meshes/" + name;
                std::filesystem::create_directories(mesh_dir);

                std::string mj = mesh_dir + "/mesh.json";
                if (std::filesystem::exists(mj))
                {
                    std::cout << "Using existing mesh: " << name << "\n";
                    context_.set_mesh(name);
                    return 0;
                }

                const auto* crypto = get_crypto(smo::kSuitePurePQC);
                if (!crypto)
                {
                    std::cerr << "Error: failed to initialize crypto\n";
                    return 1;
                }
                auto rng = crypto->default_rng();

                int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                                     std::chrono::system_clock::now().time_since_epoch())
                                     .count();
                std::string canonical = name + "|" + std::to_string(now_ms);
                auto hash_result =
                    crypto->hash.hash(BytesView(reinterpret_cast<const uint8_t*>(canonical.data()), canonical.size()));
                if (!hash_result)
                {
                    std::cerr << "Error: mesh_id hash failed\n";
                    return 1;
                }
                std::string mesh_id = smo::bytes_to_hex(hash_result.value());

                std::random_device rd;
                std::array<uint8_t, 32> hmac_raw{};
                for (auto& b : hmac_raw)
                    b = static_cast<uint8_t>(rd());
                std::ostringstream hmac_oss;
                for (uint8_t b : hmac_raw)
                    hmac_oss << std::hex << std::setw(2) << std::setfill('0') << static_cast<int>(b);
                std::string hmac_secret = hmac_oss.str();

                smo::authority::MeshAuthority authority;
                if (auto r = authority.init(*crypto, rng); !r)
                {
                    std::cerr << "Error: authority init failed: " << r.error().message << "\n";
                    return 1;
                }

                smo::authority::MeshAuthority::Config auth_cfg;
                auth_cfg.mesh_id = mesh_id;
                auth_cfg.data_dir = mesh_dir;
                auth_cfg.registry_path = mesh_dir + "/node_registry.db";

                std::string root_pubkey_hex;
                if (auto r = authority.create_mesh_keys(auth_cfg, *crypto, rng, root_pubkey_hex); !r)
                {
                    std::cerr << "Error: create mesh keys failed: " << r.error().message << "\n";
                    return 1;
                }

                std::string auth_pub_hex;
                {
                    std::ifstream pkf(mesh_dir + "/authority.pub", std::ios::binary);
                    if (pkf)
                    {
                        smo::Bytes pk_bytes((std::istreambuf_iterator<char>(pkf)), std::istreambuf_iterator<char>());
                        auth_pub_hex = smo::bytes_to_hex(pk_bytes);
                    }
                }

                int64_t now_sec = now_ms / 1000;
                {
                    std::ofstream f(mj);
                    f << "{\n";
                    f << "  \"mesh_id\": \"" << mesh_id << "\",\n";
                    f << "  \"display_name\": \"" << name << "\",\n";
                    f << "  \"authority_pubkey\": \"" << auth_pub_hex << "\",\n";
                    f << "  \"root_pubkey\": \"" << root_pubkey_hex << "\",\n";
                    f << "  \"hmac_secret\": \"" << hmac_secret << "\",\n";
                    f << "  \"cipher_suite_id\": " << static_cast<int>(smo::kSuitePurePQC) << ",\n";
                    f << "  \"epoch\": 1,\n";
                    f << "  \"created_at\": " << now_sec << "\n";
                    f << "}\n";
                }

                context_.set_mesh(name);
                std::cout << "Created and switched to mesh: " << name << "\n";
                std::cout << "  Mesh ID: " << mesh_id.substr(0, 16) << "...\n";
                std::cout << "  Keys generated: authority + root keypairs\n";
                return 0;
            }
            if (intent.flags.count("publish"))
            {
                auto current = require_current();
                if (!current)
                {
                    std::cerr << current.error().message << "\n";
                    return 1;
                }
                std::string name = current.value();
                std::cout << "Publishing mesh '" << name << "'...\n";
                std::string admin = find_smo_admin();
                std::string cmd = "\"" + admin + "\" --mesh " + name + " mesh publish";
                int rc = std::system(cmd.c_str());
                if (rc != 0)
                {
                    std::cerr << "Publish failed (run manually: " << cmd << ")\n";
                    return 1;
                }
                return 0;
            }
            if (intent.flags.count("serve"))
            {
                auto current = require_current();
                if (!current)
                {
                    std::cerr << current.error().message << "\n";
                    return 1;
                }
                std::string name = current.value();
                uint16_t port = static_cast<uint16_t>(context_.get_port().value_or(5454));
                std::cout << "Starting enroll server for mesh '" << name << "' on port " << port << "...\n";
                std::string admin = find_smo_admin();
                std::string cmd = "\"" + admin + "\" --mesh " + name + " serve --port " + std::to_string(port);
                int rc = std::system(cmd.c_str());
                if (rc != 0)
                {
                    std::cerr << "Serve failed (run manually: " << cmd << ")\n";
                    return 1;
                }
                return 0;
            }
            if (intent.flags.count("invite"))
            {
                std::string role = intent.flags.count("role") ? intent.flags.at("role") : "Member";
                std::string profile = intent.flags.count("profile") ? intent.flags.at("profile") : "server";
                std::string expire = intent.flags.count("expire") ? intent.flags.at("expire") : "1h";
                auto current = require_current();
                if (!current)
                {
                    std::cerr << current.error().message << "\n";
                    return 1;
                }
                std::string name = current.value();
                std::cout << "Generating invite for mesh '" << name << "'...\n";
                std::cout << "  Role:    " << role << "\n";
                std::cout << "  Profile: " << profile << "\n";
                std::string admin = find_smo_admin();
                std::string cmd = "\"" + admin + "\" --mesh " + name + " generate-invite " + role + " --profile " +
                                  profile + " --expire " + expire;
                int rc = std::system(cmd.c_str());
                if (rc != 0)
                {
                    std::cerr << "Invite generation failed (run manually: " << cmd << ")\n";
                    return 1;
                }
                return 0;
            }
            if (intent.flags.count("join"))
            {
                std::string token = intent.flags.count("token") ? intent.flags.at("token") : "";
                if (token.empty() && intent.flags.at("join") != "true")
                {
                    token = intent.flags.at("join");
                }
                if (token.empty())
                {
                    std::cout << "Usage: mesh join --token SMO-JOIN-...\n";
                    std::cout << "\nThe Join Token must be generated first via:\n";
                    std::cout << "  smo mesh invite\n";
                }
                else
                {
                    std::cout << "Joining mesh with token...\n";

                    get_crypto(smo::kSuiteClassical);
                    std::string data_dir = context_.get_data_dir().empty() ? home + "/node" : context_.get_data_dir();
                    std::string node_name = context_.get_node_name().empty()
                                                ? "node-" + std::to_string(current_process_id())
                                                : context_.get_node_name();
                    uint16_t port = static_cast<uint16_t>(context_.get_port().value_or(5454));

                    auto result = smo::enroll::run_join_command(token, data_dir, node_name, port, "");
                    if (!result)
                    {
                        std::cerr << "Error: " << result.error().message << "\n";
                        return 1;
                    }

                    const auto& jr = result.value();
                    std::string mesh_name = jr.mesh_id.size() >= 8 ? jr.mesh_id.substr(0, 8) : jr.mesh_id;
                    std::string mesh_dir = home + "/meshes/" + mesh_name;
                    std::filesystem::create_directories(mesh_dir);

                    {
                        std::ofstream f(mesh_dir + "/mesh.json");
                        if (f)
                        {
                            f << "{\n";
                            f << "  \"mesh_id\": \"" << jr.mesh_id << "\",\n";
                            f << "  \"role\": \"" << jr.role << "\",\n";
                            f << "  \"profile\": \"" << jr.profile << "\",\n";
                            f << "  \"bootstrap_endpoints\": [\n";
                            for (size_t i = 0; i < jr.bootstrap_endpoints.size(); ++i)
                            {
                                if (i > 0)
                                    f << ",\n";
                                f << "    \"" << jr.bootstrap_endpoints[i] << "\"";
                            }
                            f << "\n  ]\n";
                            f << "}\n";
                        }
                    }

                    context_.set_mesh(mesh_name);
                    std::cout << "Joined mesh: " << mesh_name << "\n";
                }
                return 0;
            }
            if (intent.flags.count("health"))
            {
                auto current = require_current();
                if (!current)
                {
                    std::cerr << current.error().message << "\n";
                    return 1;
                }
                std::string mesh_dir = home + "/meshes/" + current.value();
                std::string manifest_path = mesh_dir + "/mesh.json";

                if (!std::filesystem::exists(manifest_path))
                {
                    std::cout << "No genesis manifest found for mesh '" << current.value() << "'.\n";
                    return 0;
                }

                std::ifstream file(manifest_path, std::ios::binary | std::ios::ate);
                auto fsize = file.tellg();
                file.seekg(0);
                Bytes mdata(static_cast<size_t>(fsize));
                file.read(reinterpret_cast<char*>(mdata.data()), fsize);

                auto manifest = smo::genesis::GenesisManifest::deserialize(mdata);
                if (!manifest)
                {
                    std::cout << "Failed to read manifest.\n";
                    return 0;
                }

                auto& m = manifest.value();

                uint32_t online = 0;
                uint32_t total = m.authorities.preferred;

                auto health = smo::compute_health(total, online, m.authorities.minimum, m.authorities.preferred,
                                                  m.authorities.maximum);
                std::cout << "Mesh: " << current.value() << "\n";
                std::cout << health.to_display();
                return 0;
            }
            if (intent.flags.count("leave"))
            {
                context_.set_mesh("");
                std::cout << "Left current mesh.\n";
                return 0;
            }
            if (intent.flags.count("current"))
            {
                auto mesh = context_.get_current_mesh();
                std::cout << (mesh ? mesh.value() : "(none)") << "\n";
                return 0;
            }
            return 0;
        }

        static const smo::CryptoProvider* get_crypto(smo::CryptoSuiteID sid)
        {
            static bool crypto_initialized = false;
            if (!crypto_initialized)
            {
                smo::providers::register_suite1_classical();
                smo::providers::register_suite2_modern();
#ifdef SMO_WITH_PQC
                smo::providers::register_suite3_purepqc();
#endif
                crypto_initialized = true;
            }
            auto& reg = smo::CryptoRegistry::instance();
            auto prov = reg.get_suite(sid);
            return prov ? prov.value() : nullptr;
        }

        // Locate smo-admin: prefer a sibling of the current executable,
        // then fall back to PATH lookup.
        static std::string find_smo_admin()
        {
            char exe_path[4096];
            ssize_t len = ::readlink("/proc/self/exe", exe_path, sizeof(exe_path) - 1);
            if (len > 0)
            {
                exe_path[len] = '\0';
                std::filesystem::path exe(exe_path);
                auto sibling = exe.parent_path() / "smo-admin";
                if (std::filesystem::exists(sibling))
                {
                    return sibling.string();
                }
            }
            return "smo-admin";
        }

        Result<int> handle_genesis(const Intent& intent)
        {
            std::string home = smo::mesh::smo_home();

            if (intent.flags.count("create"))
            {
                std::string name = intent.flags.at("create");
                std::string profile_str = intent.flags.count("profile") ? intent.flags.at("profile") : "enterprise";
                uint32_t authorities = 3;
                if (intent.flags.count("authorities"))
                {
                    try
                    {
                        authorities = std::stoul(intent.flags.at("authorities"));
                    }
                    catch (...)
                    {
                        std::cerr << "Invalid authorities count\n";
                        return 1;
                    }
                }

                std::string mesh_dir = home + "/meshes/" + name;
                if (std::filesystem::exists(mesh_dir + "/mesh.json"))
                {
                    std::cerr << "Mesh '" << name << "' already exists.\n";
                    return 1;
                }

                std::filesystem::create_directories(mesh_dir);

                auto profile_res = smo::genesis::deployment_profile_from_string(profile_str);
                if (!profile_res)
                {
                    std::cerr << "Error: " << profile_res.error().message << "\n";
                    return 1;
                }
                auto profile = std::move(profile_res).value();

                // ── Real crypto provider (suite3 pure PQC: ML-DSA + XChaCha20 + SHA256) ──
                const smo::CryptoProvider* crypto = get_crypto(smo::kSuitePurePQC);
                if (!crypto)
                {
                    std::cerr << "Error: crypto suite " << (int)smo::kSuitePurePQC
                              << " is not registered. Build with SMO_WITH_PQC.\n";
                    return 1;
                }
                smo::RngRef rng = crypto->default_rng();

                // Recovery passphrase: env var > prompt > default
                std::string recovery_passphrase;
                const char* env_pw = std::getenv("SMO_RECOVERY_PASSPHRASE");
                if (env_pw && env_pw[0])
                {
                    recovery_passphrase = env_pw;
                }
                else if (!interactive_)
                {
                    recovery_passphrase = "smo-recovery-passphrase";
                }
                else
                {
                    std::cout << "Recovery passphrase: ";
                    std::getline(std::cin, recovery_passphrase);
                    if (recovery_passphrase.empty())
                        recovery_passphrase = "smo-recovery-passphrase";
                }

                // Generate root keypair (Suite 3 = ML-DSA)
                auto root_kp_res = crypto->signer.generate_keypair(rng);
                if (!root_kp_res)
                {
                    std::cerr << "Error: failed to generate root keypair: " << root_kp_res.error().message << "\n";
                    return 1;
                }
                auto root_kp = std::move(root_kp_res).value();
                std::string root_pub_hex = bytes_to_hex(root_kp.public_key);

                // Build a real software signer for the root session
                smo::crypto::SignerMetadata root_meta;
                root_meta.backend = "Software";
                root_meta.algorithm = "ML-DSA";
                root_meta.provider = "Suite3-PurePQC";
                root_meta.origin = "genesis";
                root_meta.created_at = 0;
                auto root_signer =
                    smo::crypto::make_software_signer_context(root_kp.secret_key, crypto->signer, std::move(root_meta));

                // ── Real GenesisCryptoProvider (RecoveryDomain: Argon2id + AES-256-GCM) ──
                smo::genesis::GenesisCryptoProvider crypto_provider;
                crypto_provider.encrypt_keypair = [crypto, &rng, mesh_id = name](BytesView plaintext,
                                                                                 const std::string& passphrase,
                                                                                 BytesView aad) -> Result<Bytes> {
                    // P0-EX: dedicated recovery domain — Argon2id (Monocypher)
                    // + AES-256-GCM (OpenSSL EVP via RecoveryCryptoProvider).
                    // No suite AEAD (XChaCha20) here (SPEC §7.8, §26.3).
                    (void)crypto;
                    smo::kdf::Argon2idParams params;
                    return smo::crypto::RecoveryCryptoProvider::seal(
                        plaintext, aad,
                        BytesView(reinterpret_cast<const uint8_t*>(passphrase.data()), passphrase.size()), params, rng);
                };
                crypto_provider.verify = [crypto](BytesView data, BytesView sig, BytesView pubkey) -> Result<bool> {
                    return crypto->signer.verify(data, sig, pubkey);
                };

                smo::genesis::GenesisWizard wizard(std::move(crypto_provider));

                auto result = wizard.run_stage_0(name, "root-node", root_pub_hex, std::move(root_signer), profile,
                                                 authorities, recovery_passphrase, root_kp.public_key,
                                                 root_kp.secret_key, static_cast<uint32_t>(crypto->suite_id), 0);

                if (!result)
                {
                    std::cerr << "Genesis failed: " << result.error().message << "\n";
                    return 1;
                }

                auto genesis_res = std::move(result).value();

                // Update mesh_state to Genesis after Stage 0 (C6.1: MeshFSM wiring)
                genesis_res.manifest.mesh_state = "Genesis";

                auto manifest_res = genesis_res.manifest.serialize();
                if (!manifest_res)
                {
                    std::cerr << "Failed to serialize manifest\n";
                    return 1;
                }
                auto manifest_data = std::move(manifest_res).value();
                auto manifest_path = mesh_dir + "/mesh.json";
                std::ofstream(manifest_path, std::ios::binary)
                    .write(reinterpret_cast<const char*>(manifest_data.data()), manifest_data.size());
                genesis_res.mesh_json_path = manifest_path;

                auto recovery_res = genesis_res.recovery_pkg.serialize();
                if (recovery_res)
                {
                    auto recovery_data = std::move(recovery_res).value();
                    auto recovery_path = mesh_dir + "/recovery.pkg";
                    std::ofstream(recovery_path, std::ios::binary)
                        .write(reinterpret_cast<const char*>(recovery_data.data()), recovery_data.size());
                    genesis_res.recovery_pkg_path = recovery_path;
                }

                context_.set_mesh(name);

                std::cout << "\n";
                std::cout << "  Genesis created!\n";
                std::cout << "\n";
                std::cout << "  Mesh:        " << name << "\n";
                std::cout << "  Profile:     " << profile_str << "\n";
                std::cout << "  Authorities: " << authorities << " slots\n";
                std::cout << "  State:       Genesis\n";
                std::cout << "\n";
                std::cout << "  To bootstrap the mesh, publish it then generate a real join token:\n";
                std::cout << "    smo mesh publish --port 7777\n";
                std::cout << "    smo mesh invite --role Authority --endpoint <host>:7777 --expire 1h\n";
                std::cout << "\n";
                std::cout << "  Then on each joining machine, run:\n";
                std::cout << "    smo mesh join --token SMO-JOIN-...\n";
                std::cout << "\n";
                std::cout << "  Files:\n";
                std::cout << "    " << manifest_path << "\n";
                std::cout << "    " << genesis_res.recovery_pkg_path << "\n";

                return 0;
            }

            if (intent.flags.count("status"))
            {
                auto current = context_.get_current_mesh();
                if (!current || current.value().empty())
                {
                    std::cout << "No mesh selected. Use 'mesh use <name>' first.\n";
                    return 0;
                }
                std::string mesh_dir = home + "/meshes/" + current.value();
                std::string manifest_path = mesh_dir + "/mesh.json";

                if (!std::filesystem::exists(manifest_path))
                {
                    std::cout << "Mesh '" << current.value() << "' has no genesis manifest yet.\n";
                    return 0;
                }

                std::ifstream file(manifest_path, std::ios::binary | std::ios::ate);
                auto size = file.tellg();
                file.seekg(0);
                Bytes data(static_cast<size_t>(size));
                file.read(reinterpret_cast<char*>(data.data()), size);

                auto manifest = smo::genesis::GenesisManifest::deserialize(data);
                if (!manifest)
                {
                    std::cout << "Failed to read manifest: " << manifest.error().message << "\n";
                    return 0;
                }

                auto& m = manifest.value();
                std::cout << "Genesis Status:\n";
                std::cout << "  Mesh:     " << m.mesh_id << "\n";
                std::cout << "  State:    " << m.state << "\n";
                std::cout << "  Profile:  " << to_string(m.profile) << "\n";
                std::cout << "  Revision: " << m.manifest_revision << "\n";
                std::cout << "  Schema:   " << m.manifest_schema << "\n";
                std::cout << "  Authorities: min=" << m.authorities.minimum << " preferred=" << m.authorities.preferred
                          << " max=" << m.authorities.maximum << "\n";
                return 0;
            }

            if (intent.flags.count("manifest"))
            {
                std::string mesh_dir = home + "/meshes/" + intent.flags.at("manifest");
                std::string manifest_path = mesh_dir + "/mesh.json";
                if (!std::filesystem::exists(manifest_path))
                {
                    std::cerr << "Manifest not found: " << manifest_path << "\n";
                    return 1;
                }
                std::ifstream file(manifest_path);
                std::cout << file.rdbuf();
                return 0;
            }

            std::cout << "Usage:\n";
            std::cout << "  genesis create <name> [--profile PROFILE] [--authorities N]\n";
            std::cout << "  genesis status\n";
            std::cout << "  genesis manifest <name>\n";
            return 0;
        }

        Result<int> handle_governance(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("governance");
                return 0;
            }
            std::string home = smo::mesh::smo_home();
            auto current = context_.get_current_mesh();
            std::string mesh_name = current ? current.value() : "";
            std::string gov_path = home + "/meshes/" + mesh_name + "/governance.state";
            if (!mesh_name.empty())
            {
                std::filesystem::create_directories(home + "/meshes/" + mesh_name);
            }

            auto load_engine = [&]() -> smo::GovernanceEngine {
                smo::GovernanceEngine engine;
                std::ifstream in(gov_path, std::ios::binary);
                if (in && mesh_name.empty() == false)
                {
                    std::stringstream ss;
                    ss << in.rdbuf();
                    const std::string& s = ss.str();
                    if (!s.empty())
                    {
                        smo::Bytes data(s.begin(), s.end());
                        auto r = engine.load_all(smo::BytesView(data.data(), data.size()));
                        if (!r)
                        {
                            std::cerr << "Warning: failed to load governance state: " << r.error().message << "\n";
                        }
                    }
                }
                return engine;
            };

            auto save_engine = [&](smo::GovernanceEngine& engine) {
                if (mesh_name.empty())
                    return;
                auto blob = engine.serialize_all();
                std::ofstream out(gov_path, std::ios::binary | std::ios::trunc);
                out.write(reinterpret_cast<const char*>(blob.data()), static_cast<std::streamsize>(blob.size()));
            };

            if (intent.flags.count("propose"))
            {
                smo::GovernanceEngine engine = load_engine();

                std::string action_str = intent.flags.count("propose") ? intent.flags.at("propose") : "add_authority";
                smo::GovernanceAction action = smo::GovernanceAction::AddAuthority;
                if (action_str == "remove_authority")
                    action = smo::GovernanceAction::RemoveAuthority;
                else if (action_str == "suspend_authority")
                    action = smo::GovernanceAction::SuspendAuthority;
                else if (action_str == "resume_authority")
                    action = smo::GovernanceAction::ResumeAuthority;
                else if (action_str == "change_quorum")
                    action = smo::GovernanceAction::ChangeQuorum;
                else if (action_str == "change_policy")
                    action = smo::GovernanceAction::ChangePolicy;
                else if (action_str == "update_manifest")
                    action = smo::GovernanceAction::UpdateManifest;
                else if (action_str == "upgrade_runtime")
                    action = smo::GovernanceAction::UpgradeRuntime;
                else if (action_str == "cert_revoke")
                    action = smo::GovernanceAction::CertificateRevocation;

                smo::GovernanceProposal prop;
                prop.action = action;
                prop.payload = Bytes{0x01};
                prop.created_at = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                      std::chrono::system_clock::now().time_since_epoch())
                                      .count();
                prop.state = smo::ProposalState::Signing;

                int total_auths = 3;
                prop.threshold = smo::default_quorum(action, total_auths);
                if (intent.flags.count("tier") && intent.flags.at("tier") == "constitution")
                {
                    prop.tier = smo::GovernanceTier::Constitution;
                }
                else
                {
                    prop.tier = smo::action_to_tier(action);
                }

                auto pid = engine.submit(std::move(prop));
                if (!pid)
                {
                    std::cerr << "Failed to create proposal: " << pid.error().message << "\n";
                    return 1;
                }
                save_engine(engine);
                std::cout << "Proposal created: ID=" << pid.value().value << "\n";
                std::cout << "Action: " << to_string(action) << "\n";
                std::cout << "Tier: " << to_string(action_to_tier(action)) << "\n";
                std::cout << "Threshold: " << prop.threshold << "\n";
                return 0;
            }

            if (intent.flags.count("list"))
            {
                smo::GovernanceEngine engine = load_engine();
                auto pending = engine.pending();
                if (pending.empty())
                {
                    std::cout << "No pending governance proposals.\n";
                    return 0;
                }
                std::cout << "Governance proposals (" << pending.size() << " pending):\n";
                for (const auto& p : pending)
                {
                    std::cout << "  Proposal " << p.id.value << ": " << to_string(p.action) << " [" << to_string(p.tier)
                              << "] threshold=" << p.threshold << " sigs=" << p.signatures.size() << "\n";
                }
                return 0;
            }

            if (intent.flags.count("status"))
            {
                std::cout << "Governance Engine:\n";
                std::cout << "  Tier: Membership (Level A) / Constitution (Level B) / Unanimous\n";
                std::cout << "  Membership quorum:     ceil(2N/3)\n";
                std::cout << "  Constitution quorum:   ceil(3N/4)\n";
                std::cout << "  Unanimous:             N/N\n";
                return 0;
            }

            std::cout << "Usage:\n";
            std::cout << "  governance propose <action> [--tier membership|constitution]\n";
            std::cout << "  governance list\n";
            std::cout << "  governance status\n";
            return 0;
        }

        Result<int> handle_recovery(const Intent& intent)
        {
            std::string home = smo::mesh::smo_home();
            auto current = context_.get_current_mesh();

            if (intent.flags.count("help") || intent.flags.count("h"))
            {
                std::cout << command_help("recovery");
                return 0;
            }

            if (intent.flags.count("restore"))
            {
                if (!current)
                {
                    std::cerr << "No mesh selected. Use 'mesh use <name>' first.\n";
                    return 1;
                }
                std::string mesh_dir = home + "/meshes/" + current.value();

                std::string passphrase = intent.flags.count("passphrase") ? intent.flags.at("passphrase") : "";

                if (passphrase.empty())
                {
                    std::cout << "Recovery passphrase required. Use --passphrase <phrase>\n";
                    return 1;
                }

                smo::recovery::RecoveryConfig cfg;
                cfg.recovery_pkg_path = mesh_dir + "/recovery.pkg";
                cfg.manifest_path = mesh_dir + "/mesh.json";
                cfg.registry_path = mesh_dir + "/node_registry.db";

                smo::recovery::RecoveryEngine engine(cfg);

                auto mode = engine.assess_mode(5, 3, 3);
                if (mode == smo::recovery::RecoveryMode::None)
                {
                    std::cout << "Mesh has sufficient quorum; no recovery needed.\n";
                    return 0;
                }

                auto session = engine.start_soft(current.value(), "root-node", 1, passphrase, 0);

                if (!session)
                {
                    std::cerr << "Soft recovery failed: " << session.error().message << "\n";
                    return 1;
                }

                std::cout << "Soft recovery started.\n";
                std::cout << "Session: " << session.value().session_id << "\n";
                std::cout << "New epoch will be: " << session.value().new_epoch << "\n";
                return 0;
            }

            if (intent.flags.count("force"))
            {
                if (!current)
                {
                    std::cerr << "No mesh selected. Use 'mesh use <name>' first.\n";
                    return 1;
                }
                std::string mesh_dir = home + "/meshes/" + current.value();

                std::string passphrase = intent.flags.count("passphrase") ? intent.flags.at("passphrase") : "";

                if (passphrase.empty())
                {
                    std::cout << "WARNING: Hard recovery invalidates ALL certificates.\n";
                    std::cout << "Recovery passphrase required. Use --passphrase <phrase>\n";
                    return 1;
                }

                std::cout << "WARNING: Hard recovery will:\n";
                std::cout << "  1. Increment epoch (invalidate all certs)\n";
                std::cout << "  2. Clear all authorities\n";
                std::cout << "  3. Require fresh bootstrap\n";
                std::cout << "\nType 'yes' to confirm: ";
                std::string confirm;
                std::getline(std::cin, confirm);
                if (confirm != "yes")
                {
                    std::cout << "Hard recovery cancelled.\n";
                    return 0;
                }

                smo::recovery::RecoveryConfig cfg;
                cfg.recovery_pkg_path = mesh_dir + "/recovery.pkg";
                cfg.manifest_path = mesh_dir + "/mesh.json";
                cfg.registry_path = mesh_dir + "/node_registry.db";

                smo::recovery::RecoveryEngine engine(cfg);

                auto session = engine.start_hard(current.value(), "root-node", 1, passphrase, 0);

                if (!session)
                {
                    std::cerr << "Hard recovery failed: " << session.error().message << "\n";
                    return 1;
                }

                std::cout << "Hard recovery session created.\n";
                std::cout << "Session: " << session.value().session_id << "\n";
                std::cout << "New epoch: " << session.value().new_epoch << "\n";
                std::cout << "Execute with: recovery commit\n";
                return 0;
            }

            if (intent.flags.count("status"))
            {
                std::cout << "Recovery status:\n";
                std::cout << "  Mode: " << (current ? current.value() : "(no mesh)") << "\n";
                std::cout << "  Recovery: Not in progress\n";
                return 0;
            }

            // C8: Shamir SSS split command
            if (intent.flags.count("split"))
            {
                return handle_recovery_split(intent);
            }

            // C8: Shamir SSS combine command
            if (intent.flags.count("combine"))
            {
                return handle_recovery_combine(intent);
            }

            std::cout << "Usage:\n";
            std::cout << "  recovery restore [--passphrase PHRASE]\n";
            std::cout << "  recovery force --passphrase PHRASE\n";
            std::cout << "  recovery status\n";
            std::cout << "  recovery split --threshold M --shares N --output FILE --passphrases PASS1,PASS2,...\n";
            std::cout << "  recovery combine --input SHARE1.pkg SHARE2.pkg ... --output root.key --passphrases "
                         "PASS1,PASS2,...\n";
            return 0;
        }

        Result<int> handle_recovery_split(const Intent& intent)
        {
            // Parse arguments
            uint8_t threshold = 0;
            uint8_t total_shares = 0;
            std::string output_file;
            std::string mesh_id;
            std::string passphrases_str;

            if (intent.flags.count("threshold"))
            {
                try
                {
                    threshold = static_cast<uint8_t>(std::stoi(intent.flags.at("threshold")));
                }
                catch (...)
                {
                    std::cerr << "Invalid threshold value\n";
                    return 1;
                }
            }
            else
            {
                std::cerr << "Missing required flag: --threshold M\n";
                return 1;
            }

            if (intent.flags.count("shares"))
            {
                try
                {
                    total_shares = static_cast<uint8_t>(std::stoi(intent.flags.at("shares")));
                }
                catch (...)
                {
                    std::cerr << "Invalid shares value\n";
                    return 1;
                }
            }
            else
            {
                std::cerr << "Missing required flag: --shares N\n";
                return 1;
            }

            if (intent.flags.count("output"))
            {
                output_file = intent.flags.at("output");
            }
            else
            {
                std::cerr << "Missing required flag: --output FILE\n";
                return 1;
            }

            if (intent.flags.count("mesh"))
            {
                mesh_id = intent.flags.at("mesh");
            }
            else
            {
                std::cerr << "Missing required flag: --mesh MESH_ID\n";
                return 1;
            }

            if (intent.flags.count("passphrases"))
            {
                passphrases_str = intent.flags.at("passphrases");
            }
            else
            {
                std::cerr << "Missing required flag: --passphrases PASS1,PASS2,...\n";
                return 1;
            }

            // Parse passphrases
            std::vector<std::string> passphrases;
            std::stringstream ss(passphrases_str);
            std::string token;
            while (std::getline(ss, token, ','))
            {
                passphrases.push_back(token);
            }

            if (passphrases.size() != total_shares)
            {
                std::cerr << "Passphrase count (" << passphrases.size() << ") must equal total_shares ("
                          << static_cast<int>(total_shares) << ")\n";
                return 1;
            }

            if (threshold == 0 || threshold > total_shares)
            {
                std::cerr << "Invalid threshold: 1 <= threshold <= shares\n";
                return 1;
            }

            // Load or generate root keypair
            std::string home_dir = smo::mesh::smo_home();
            std::string mesh_dir = home_dir + "/meshes/" + mesh_id;
            if (!std::filesystem::is_directory(mesh_dir))
            {
                std::cerr << "Mesh directory not found: " << mesh_dir << "\n";
                return 1;
            }

            // Try to load existing root keypair from authority keys
            std::string root_priv_path = mesh_dir + "/root.sec";
            std::string root_pub_path = mesh_dir + "/root.pub";

            smo::genesis::UnlockedKeypair keypair;

            if (std::filesystem::exists(root_priv_path) && std::filesystem::exists(root_pub_path))
            {
                std::ifstream priv_file(root_priv_path, std::ios::binary);
                std::ifstream pub_file(root_pub_path, std::ios::binary);
                if (!priv_file || !pub_file)
                {
                    std::cerr << "Failed to read root key files\n";
                    return 1;
                }
                keypair.secret_key.assign((std::istreambuf_iterator<char>(priv_file)),
                                          std::istreambuf_iterator<char>());
                keypair.public_key.assign((std::istreambuf_iterator<char>(pub_file)), std::istreambuf_iterator<char>());
            }
            else
            {
                // Generate new keypair
                auto crypto = get_crypto(smo::kSuiteClassical);
                if (!crypto)
                {
                    std::cerr << "Failed to initialize crypto\n";
                    return 1;
                }
                auto rng = crypto->default_rng();
                auto kp = signer::Ed25519Provider::generate_keypair(rng);
                keypair.public_key = std::move(kp.public_key);
                keypair.secret_key = std::move(kp.secret_key);
            }

            // Default Argon2id params (fast for testing, production should use higher)
            smo::kdf::Argon2idParams params;
            params.memory_kib = 8192;
            params.iterations = 2;
            params.lanes = 4;

            // Create RecoveryPackageV2
            const auto* crypto = get_crypto(smo::kSuiteClassical);
            if (!crypto)
            {
                std::cerr << "Failed to initialize crypto\n";
                return 1;
            }
            auto rng = crypto->default_rng();
            auto pkg_res = smo::genesis::RecoveryPackageV2::create(mesh_id, keypair, threshold, total_shares, params,
                                                                   passphrases, rng);
            if (!pkg_res)
            {
                std::cerr << "Failed to create recovery package: " << pkg_res.error().message << "\n";
                return 1;
            }

            auto pkg = std::move(pkg_res).value();
            auto ser = pkg.serialize();
            if (!ser)
            {
                std::cerr << "Failed to serialize recovery package: " << ser.error().message << "\n";
                return 1;
            }

            // Write output file
            std::ofstream out(output_file, std::ios::binary | std::ios::trunc);
            if (!out)
            {
                std::cerr << "Failed to open output file: " << output_file << "\n";
                return 1;
            }
            out.write(reinterpret_cast<const char*>(ser.value().data()), ser.value().size());
            out.close();

            std::cout << "Recovery package created: " << output_file << "\n";
            std::cout << "  Mesh ID: " << mesh_id << "\n";
            std::cout << "  Threshold: " << static_cast<int>(threshold) << " of " << static_cast<int>(total_shares)
                      << " shares\n";
            std::cout << "  Root public key: " << bytes_to_hex(keypair.public_key).substr(0, 16) << "...\n";

            return 0;
        }

        Result<int> handle_recovery_combine(const Intent& intent)
        {
            // Parse arguments
            std::vector<std::string> input_files;
            std::string output_file;
            std::string passphrases_str;

            // Collect positional args as input files (after --input flag or bare args)
            for (const auto& arg : intent.args)
            {
                if (arg != "combine") // skip the subcommand
                    input_files.push_back(arg);
            }

            if (intent.flags.count("input"))
            {
                // If --input is provided, parse comma-separated or space-separated
                std::string input_str = intent.flags.at("input");
                std::stringstream ss(input_str);
                std::string token;
                while (std::getline(ss, token, ','))
                {
                    if (!token.empty())
                        input_files.push_back(token);
                }
            }

            if (input_files.empty())
            {
                std::cerr << "Missing required argument: --input SHARE1.pkg SHARE2.pkg ...\n";
                return 1;
            }

            if (intent.flags.count("output"))
            {
                output_file = intent.flags.at("output");
            }
            else
            {
                std::cerr << "Missing required flag: --output root.key\n";
                return 1;
            }

            if (intent.flags.count("passphrases"))
            {
                passphrases_str = intent.flags.at("passphrases");
            }
            else
            {
                std::cerr << "Missing required flag: --passphrases PASS1,PASS2,...\n";
                return 1;
            }

            // Parse passphrases (format: "index1:pass1,index2:pass2,...")
            std::vector<std::pair<uint8_t, std::string>> passphrases;
            std::stringstream ss(passphrases_str);
            std::string token;
            while (std::getline(ss, token, ','))
            {
                size_t colon = token.find(':');
                if (colon == std::string::npos)
                {
                    std::cerr << "Passphrase format must be 'index:passphrase', got: " << token << "\n";
                    return 1;
                }
                try
                {
                    uint8_t idx = static_cast<uint8_t>(std::stoi(token.substr(0, colon)));
                    std::string pass = token.substr(colon + 1);
                    passphrases.emplace_back(idx, pass);
                }
                catch (...)
                {
                    std::cerr << "Invalid passphrase entry: " << token << "\n";
                    return 1;
                }
            }

            if (passphrases.empty())
            {
                std::cerr << "At least one passphrase required\n";
                return 1;
            }

            // Load and merge all input packages (they should be identical except for encrypted shares)
            smo::genesis::RecoveryPackageV2 merged_pkg;
            bool first = true;

            for (const auto& file : input_files)
            {
                std::ifstream in(file, std::ios::binary);
                if (!in)
                {
                    std::cerr << "Failed to open input file: " << file << "\n";
                    return 1;
                }
                std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                in.close();

                Bytes data(content.begin(), content.end());
                auto pkg_res = smo::genesis::RecoveryPackageV2::deserialize(BytesView(data));
                if (!pkg_res)
                {
                    std::cerr << "Failed to parse " << file << ": " << pkg_res.error().message << "\n";
                    return 1;
                }

                if (first)
                {
                    merged_pkg = std::move(pkg_res).value();
                    first = false;
                }
                else
                {
                    // Merge shares from this package
                    auto& pkg = pkg_res.value();
                    for (const auto& share : pkg.shares)
                    {
                        bool found = false;
                        for (auto& existing : merged_pkg.shares)
                        {
                            if (existing.shareholder_index == share.shareholder_index)
                            {
                                existing = share;
                                found = true;
                                break;
                            }
                        }
                        if (!found)
                        {
                            merged_pkg.shares.push_back(share);
                        }
                    }
                }
            }

            // Recover keypair
            auto kp_res = merged_pkg.recover(passphrases);
            if (!kp_res)
            {
                std::cerr << "Recovery failed: " << kp_res.error().message << "\n";
                return 1;
            }

            auto keypair = std::move(kp_res).value();

            // Write output (private key)
            std::ofstream out(output_file, std::ios::binary | std::ios::trunc);
            if (!out)
            {
                std::cerr << "Failed to open output file: " << output_file << "\n";
                return 1;
            }
            out.write(reinterpret_cast<const char*>(keypair.secret_key.data()), keypair.secret_key.size());
            out.close();

            std::cout << "Root key recovered: " << output_file << "\n";
            std::cout << "  Public key: " << bytes_to_hex(keypair.public_key).substr(0, 16) << "...\n";
            std::cout << "  Used " << passphrases.size()
                      << " shares (threshold: " << static_cast<int>(merged_pkg.threshold) << ")\n";

            return 0;
        }

        Result<int> handle_connect(const Intent& intent)
        {
            if (intent.args.empty())
            {
                if (context_.is_connected())
                {
                    std::cout << "Connected to: " << context_.get_connected_node() << "\n";
                }
                else
                {
                    std::cout << "Not connected.\n";
                }
                return 0;
            }
            auto res = context_.connect(intent.args[0]);
            if (res)
            {
                std::cout << "Connected to " << intent.args[0] << "\n";
            }
            return res ? 0 : 1;
        }

        Result<int> handle_disconnect(const Intent&)
        {
            context_.disconnect();
            std::cout << "Disconnected.\n";
            return 0;
        }

        Result<int> handle_discover(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("discover");
                return 0;
            }
            std::string home = smo::mesh::smo_home();
            auto current = context_.get_current_mesh();
            std::string mesh_name = current ? current.value() : "";

            if (intent.flags.count("live"))
            {
                if (!context_.is_connected())
                {
                    std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                    return 1;
                }
                std::unordered_map<std::string, std::string> args;
                args["command"] = "true";
                auto net_res = context_.network_execute(context_.get_connected_node(), 0x2C, "exec", args);
                if (!net_res)
                {
                    std::cerr << "Error: " << net_res.error().message << "\n";
                    return 1;
                }
                std::cout << "Peer " << context_.get_connected_node() << " is reachable (PQ handshake OK).\n";
                return 0;
            }

            std::cout << "Peer discovery (mesh: " << (mesh_name.empty() ? "(none)" : mesh_name) << ")\n";
            if (mesh_name.empty())
            {
                std::cout << "  No active mesh. Use 'mesh use <name>' first.\n";
                return 0;
            }

            std::string manifest_path = home + "/meshes/" + mesh_name + "/mesh.json";
            if (!std::filesystem::exists(manifest_path))
            {
                std::cout << "  No manifest for mesh '" << mesh_name << "'.\n";
                return 0;
            }

            std::ifstream file(manifest_path);
            std::string line;
            std::vector<std::string> endpoints;
            while (std::getline(file, line))
            {
                auto pos = line.find("bootstrap_endpoints");
                if (pos != std::string::npos)
                {
                    std::string rest = line.substr(pos + 20);
                    size_t b = rest.find('[');
                    size_t e = rest.find(']');
                    if (b != std::string::npos && e != std::string::npos)
                    {
                        std::string list = rest.substr(b + 1, e - b - 1);
                        std::stringstream ss(list);
                        std::string item;
                        while (std::getline(ss, item, ','))
                        {
                            auto c1 = item.find('"');
                            auto c2 = item.rfind('"');
                            if (c1 != std::string::npos && c2 > c1)
                                endpoints.push_back(item.substr(c1 + 1, c2 - c1 - 1));
                        }
                    }
                }
            }
            if (endpoints.empty())
            {
                std::cout << "  No bootstrap endpoints recorded.\n";
            }
            else
            {
                std::cout << "  Bootstrap endpoints:\n";
                for (const auto& ep : endpoints)
                {
                    std::cout << "    - " << ep << "\n";
                }
            }
            if (context_.is_connected())
            {
                std::cout << "  Connected: " << context_.get_connected_node() << "\n";
            }
            return 0;
        }

        Result<int> handle_export(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("export");
                return 0;
            }
            std::string home = smo::mesh::smo_home();
            auto current = context_.get_current_mesh();
            std::string mesh_name = current ? current.value() : "";
            std::string out_file = intent.flags.count("file") ? intent.flags.at("file") : "";

            if (intent.flags.count("context"))
            {
                if (out_file.empty())
                {
                    std::cout << "Usage: export --context --file <path>\n";
                    return 1;
                }
                std::ofstream out(out_file, std::ios::trunc);
                if (!out)
                {
                    std::cerr << "Error: cannot open output file: " << out_file << "\n";
                    return 1;
                }
                out << "{\n";
                out << "  \"mesh\": \"" << mesh_name << "\",\n";
                out << "  \"control\": " << (int)context_.get_control_level() << ",\n";
                out << "  \"scope\": " << (int)context_.get_scope() << ",\n";
                out << "  \"timeout_ms\": " << context_.get_timeout() << ",\n";
                out << "  \"retry\": " << context_.get_retry() << ",\n";
                auto sel = context_.get_selection();
                out << "  \"selection_active\": " << (sel ? "true" : "false") << "\n";
                out << "}\n";
                out.close();
                std::cout << "Context exported to " << out_file << "\n";
                return 0;
            }

            if (intent.flags.count("mesh"))
            {
                std::string target = intent.flags.at("mesh");
                if (out_file.empty())
                {
                    std::cout << "Usage: export --mesh NAME --file <path>\n";
                    return 1;
                }
                std::string manifest_path = home + "/meshes/" + target + "/mesh.json";
                if (!std::filesystem::exists(manifest_path))
                {
                    std::cerr << "Mesh '" << target << "' has no manifest.\n";
                    return 1;
                }
                std::ifstream in(manifest_path, std::ios::binary);
                std::ofstream out(out_file, std::ios::binary | std::ios::trunc);
                out << in.rdbuf();
                out.close();
                std::cout << "Mesh '" << target << "' manifest exported to " << out_file << "\n";
                return 0;
            }

            std::cout << "Usage:\n";
            std::cout << "  export --context --file <path>\n";
            std::cout << "  export --mesh <name> --file <path>\n";
            return 0;
        }

        Result<int> handle_session(const Intent& intent)
        {
            if (intent.flags.count("status"))
            {
                if (context_.is_connected())
                {
                    std::cout << "Active session: " << context_.get_connected_node() << "\n";
                }
                else
                {
                    std::cout << "No active session.\n";
                }
            }
            return 0;
        }

        Result<int> handle_history(const Intent& intent)
        {
            const auto& hist = context_.get_history();
            size_t limit = 20;
            if (intent.flags.count("limit"))
            {
                try
                {
                    limit = std::stoul(intent.flags.at("limit"));
                }
                catch (...)
                {
                }
            }
            size_t start = hist.size() > limit ? hist.size() - limit : 0;
            for (size_t i = start; i < hist.size(); ++i)
            {
                std::cout << std::setw(4) << (i + 1) << ": " << hist[i] << "\n";
            }
            return 0;
        }

        Result<int> handle_trace(const Intent& intent)
        {
            if (wants_help(intent))
            {
                std::cout << command_help("trace");
                return 0;
            }
            if (intent.args.empty())
            {
                std::cout << "Usage: trace <contract_id>\n";
                return 1;
            }
            if (!context_.is_connected())
            {
                std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                return 1;
            }
            std::unordered_map<std::string, std::string> args;
            args["contract_id"] = intent.args[0];
            auto net_res = context_.network_execute(context_.get_connected_node(),
                                                    static_cast<uint32_t>(smo::Opcode::CONTRACT_MGMT), "trace", args);
            if (!net_res)
            {
                std::cerr << "Error: " << net_res.error().message << "\n";
                return 1;
            }
            std::cout << "[session " << context_.get_connected_node() << "] trace " << intent.args[0] << "\n";
            std::cout << net_res.value() << "\n";
            return 0;
        }

        // ── Trust: peer trust scores + witness attestation (RFC 0017) ──
        // Maps to the daemon's TrustContract over the WITNESS opcode (0x2E).
        Result<int> handle_trust(const Intent& intent)
        {
            if (!context_.is_connected())
            {
                std::cerr << "No active session. Use 'connect <host>:<port>' first.\n";
                return 1;
            }

            std::unordered_map<std::string, std::string> args;
            std::string method;

            if (intent.flags.empty())
            {
                method = "status";
            }
            else if (intent.flags.count("status"))
            {
                method = "status";
            }
            else if (intent.flags.count("score"))
            {
                method = "score";
                args["node"] = intent.flags.at("score");
            }
            if (intent.flags.count("record"))
            {
                method = "record";
                args["node"] = intent.flags.at("record");
                args["outcome"] = intent.flags.count("outcome") ? intent.flags.at("outcome") : "success";
            }
            if (intent.flags.count("attest"))
            {
                method = "attest";
                args["witness"] = intent.flags.at("attest");
                if (intent.flags.count("subject"))
                    args["subject"] = intent.flags.at("subject");
                if (intent.flags.count("claimed"))
                    args["claimed_score"] = intent.flags.at("claimed");
                if (intent.flags.count("payload"))
                    args["attestation_base64"] = intent.flags.at("payload");
            }
            if (intent.flags.count("select"))
            {
                method = "select";
                args["requester"] = intent.flags.at("select");
                if (intent.flags.count("peers"))
                    args["peers"] = intent.flags.at("peers");
            }
            if (intent.flags.count("anchors"))
            {
                method = "anchors";
                args["action"] = intent.flags.at("anchors");
                if (intent.flags.count("node"))
                    args["node"] = intent.flags.at("node");
            }

            if (method.empty())
            {
                std::cerr
                    << "Usage: trust --status | --score <node> | --record <node> --outcome <success|failure|offline> "
                    << "| --attest <witness> --subject <node> --claimed <0..1> | --select <requester> | --anchors "
                       "list\n";
                return 1;
            }

            auto net_res = context_.network_execute(context_.get_connected_node(),
                                                    static_cast<uint32_t>(smo::Opcode::WITNESS), method, args);
            if (!net_res)
            {
                std::cerr << "Error: " << net_res.error().message << "\n";
                return 1;
            }
            std::cout << "[session " << context_.get_connected_node() << "] trust " << method << "\n";
            std::cout << net_res.value() << "\n";
            return 0;
        }
        // ---- Local (offline) filesystem operations ----

        Result<int> handle_local_filesystem(const Intent& intent)
        {
            namespace fs = std::filesystem;
            const std::string& cmd = intent.opcode;
            auto arg = [&](size_t i) -> std::string { return i < intent.args.size() ? intent.args[i] : ""; };

            if (cmd == "pwd")
            {
                auto cwd = fs::current_path();
                std::cout << cwd.string() << "\n";
                return 0;
            }

            if (cmd == "cd")
            {
                std::error_code ec;
                fs::current_path(arg(0), ec);
                if (ec)
                {
                    std::cerr << "Error: cannot change directory to '" << arg(0) << "': " << ec.message() << "\n";
                    return 1;
                }
                return 0;
            }

            if (cmd == "echo")
            {
                for (size_t i = 0; i < intent.args.size(); ++i)
                {
                    if (i > 0)
                        std::cout << " ";
                    std::cout << intent.args[i];
                }
                std::cout << "\n";
                return 0;
            }

            if (cmd == "cat")
            {
                std::ifstream in(arg(0), std::ios::binary);
                if (!in)
                {
                    std::cerr << "Error: cannot open '" << arg(0) << "'\n";
                    return 1;
                }
                std::cout << in.rdbuf();
                return 0;
            }

            if (cmd == "touch")
            {
                std::error_code ec;
                fs::create_directories(fs::path(arg(0)).parent_path(), ec);
                std::ofstream out(arg(0), std::ios::app);
                out.close();
                if (!out)
                {
                    std::cerr << "Error: cannot create '" << arg(0) << "'\n";
                    return 1;
                }
                return 0;
            }

            if (cmd == "mkdir")
            {
                std::error_code ec;
                if (intent.flags.count("parents"))
                    fs::create_directories(arg(0), ec);
                else
                    fs::create_directory(arg(0), ec);
                if (ec)
                {
                    std::cerr << "Error: cannot create directory '" << arg(0) << "': " << ec.message() << "\n";
                    return 1;
                }
                return 0;
            }

            if (cmd == "rm")
            {
                std::error_code ec;
                if (intent.flags.count("recursive"))
                    fs::remove_all(arg(0), ec);
                else
                    fs::remove(arg(0), ec);
                if (ec && !intent.flags.count("force"))
                {
                    std::cerr << "Error: cannot remove '" << arg(0) << "': " << ec.message() << "\n";
                    return 1;
                }
                return 0;
            }

            if (cmd == "cp")
            {
                std::error_code ec;
                auto opts = fs::copy_options::overwrite_existing;
                if (intent.flags.count("recursive"))
                    opts |= fs::copy_options::recursive;
                fs::copy(arg(0), arg(1), opts, ec);
                if (ec)
                {
                    std::cerr << "Error: cannot copy '" << arg(0) << "' -> '" << arg(1) << "': " << ec.message()
                              << "\n";
                    return 1;
                }
                return 0;
            }

            if (cmd == "mv")
            {
                std::error_code ec;
                fs::rename(arg(0), arg(1), ec);
                if (ec)
                {
                    std::cerr << "Error: cannot move '" << arg(0) << "' -> '" << arg(1) << "': " << ec.message()
                              << "\n";
                    return 1;
                }
                return 0;
            }

            if (cmd == "ls")
            {
                fs::path target = arg(0).empty() ? "." : arg(0);
                std::error_code ec;
                if (!fs::exists(target, ec))
                {
                    std::cerr << "Error: '" << target.string() << "': no such file or directory\n";
                    return 1;
                }
                const bool recursive = intent.flags.count("recursive");
                const bool long_fmt = intent.flags.count("long");

                auto entry_line = [&](const fs::path& p) -> std::string {
                    std::error_code lec;
                    bool is_dir = fs::is_directory(p, lec);
                    if (!long_fmt)
                        return p.filename().string() + (is_dir ? "/" : "");
                    auto size = fs::is_directory(p, lec) ? 0 : fs::file_size(p, lec);
                    std::ostringstream oss;
                    oss << (is_dir ? 'd' : '-') << ' ' << std::setw(12) << (lec ? 0 : size) << ' '
                        << p.filename().string();
                    return oss.str();
                };

                if (recursive)
                {
                    std::function<void(const fs::path&)> walk = [&](const fs::path& p) {
                        std::cout << p.string() << ":\n";
                        std::error_code dec;
                        for (const auto& entry :
                             fs::directory_iterator(p, fs::directory_options::skip_permission_denied, dec))
                        {
                            if (dec)
                                break;
                            std::cout << "  " << entry_line(entry.path()) << "\n";
                        }
                        for (const auto& entry :
                             fs::directory_iterator(p, fs::directory_options::skip_permission_denied, dec))
                        {
                            if (dec)
                                break;
                            if (entry.is_directory())
                                walk(entry.path());
                        }
                    };
                    walk(target);
                }
                else
                {
                    std::error_code dec;
                    for (const auto& entry :
                         fs::directory_iterator(target, fs::directory_options::skip_permission_denied, dec))
                    {
                        if (dec)
                            break;
                        std::cout << entry_line(entry.path()) << "\n";
                    }
                }
                return 0;
            }

            if (cmd == "stat")
            {
                fs::path p = arg(0);
                std::error_code ec;
                if (!fs::exists(p, ec))
                {
                    std::cerr << "Error: '" << p.string() << "' does not exist\n";
                    return 1;
                }
                bool is_dir = fs::is_directory(p, ec);
                std::cout << "  File: " << p.string() << "\n";
                std::cout << "  Type: " << (is_dir ? "directory" : "regular file") << "\n";
                if (!is_dir)
                    std::cout << "  Size: " << fs::file_size(p, ec) << " bytes\n";
                auto perms = fs::status(p, ec).permissions() & fs::perms::mask;
                std::ostringstream mode_oss;
                mode_oss << std::oct << static_cast<int>(perms);
                std::cout << "  Mode: " << std::setw(6) << std::setfill('0') << mode_oss.str() << std::setfill(' ')
                          << "\n";
                return 0;
            }

            std::cerr << "Unknown filesystem operation: " << cmd << "\n";
            return 1;
        }

        // ---- Local (offline) process operations ----

#ifndef _WIN32
        struct LocalProcStat
        {
            long pid = 0;
            long ppid = 0;
            char state = '?';
            std::string command;
            unsigned long long utime = 0;
            unsigned long long stime = 0;
            long rss_pages = 0;
        };

        static bool read_proc_stat(long pid, LocalProcStat& out)
        {
            std::ifstream in("/proc/" + std::to_string(pid) + "/stat");
            if (!in)
                return false;
            std::string line;
            std::getline(in, line);
            auto open_paren = line.find('(');
            auto close_paren = line.rfind(')');
            if (open_paren == std::string::npos || close_paren == std::string::npos || close_paren <= open_paren)
                return false;
            out.pid = pid;
            out.command = line.substr(open_paren + 1, close_paren - open_paren - 1);
            if (out.command.empty())
                out.command = "[" + std::to_string(pid) + "]";
            std::istringstream fields(line.substr(close_paren + 2));
            std::string tok;
            std::vector<std::string> f;
            while (fields >> tok)
                f.push_back(tok);
            if (f.size() < 22)
                return false;
            out.state = f[0].empty() ? '?' : f[0][0];
            out.ppid = std::atol(f[1].c_str());
            out.utime = std::strtoull(f[11].c_str(), nullptr, 10);
            out.stime = std::strtoull(f[12].c_str(), nullptr, 10);
            out.rss_pages = std::atol(f[21].c_str());
            return true;
        }

        static uid_t proc_uid(long pid)
        {
            std::ifstream in("/proc/" + std::to_string(pid) + "/status");
            std::string line;
            while (std::getline(in, line))
            {
                if (line.rfind("Uid:", 0) == 0)
                {
                    std::istringstream ss(line);
                    std::string key;
                    long uid = 0;
                    ss >> key >> uid;
                    return static_cast<uid_t>(uid);
                }
            }
            return 0;
        }

        static std::string uid_to_name(uid_t uid)
        {
            struct passwd* pw = ::getpwuid(uid);
            if (pw && pw->pw_name)
                return pw->pw_name;
            return std::to_string(uid);
        }

        static std::vector<long> numeric_proc_pids()
        {
            std::vector<long> pids;
            for (const auto& entry : std::filesystem::directory_iterator("/proc"))
            {
                if (!entry.is_directory())
                    continue;
                const std::string name = entry.path().filename().string();
                if (name.empty() || name.find_first_not_of("0123456789") != std::string::npos)
                    continue;
                pids.push_back(std::atol(name.c_str()));
            }
            std::sort(pids.begin(), pids.end());
            return pids;
        }

        Result<int> handle_local_process(const Intent& intent)
        {
            const std::string& cmd = intent.opcode;

            if (cmd == "ps")
            {
                std::cout << std::left << std::setw(8) << "PID" << std::setw(8) << "PPID" << std::setw(10) << "USER"
                          << std::setw(6) << "STAT"
                          << "COMMAND\n";
                for (long pid : numeric_proc_pids())
                {
                    LocalProcStat st;
                    if (!read_proc_stat(pid, st))
                        continue;
                    std::string user = uid_to_name(proc_uid(pid));
                    if (intent.flags.count("user") && intent.flags.at("user") != user)
                        continue;
                    std::cout << std::left << std::setw(8) << pid << std::setw(8) << st.ppid << std::setw(10) << user
                              << std::setw(6) << st.state << st.command << "\n";
                }
                return 0;
            }

            if (cmd == "kill")
            {
                if (intent.args.empty())
                {
                    std::cerr << "Usage: kill <pid> [--signal SIG] [--force]\n";
                    return 1;
                }
                long pid = std::atol(intent.args[0].c_str());
                if (pid <= 0)
                {
                    std::cerr << "Error: invalid pid '" << intent.args[0] << "'\n";
                    return 1;
                }
                int sig = SIGTERM;
                if (intent.flags.count("signal"))
                    sig = std::atoi(intent.flags.at("signal").c_str());
                if (intent.flags.count("force"))
                    sig = SIGKILL;
                if (::kill(static_cast<pid_t>(pid), sig) != 0)
                {
                    std::cerr << "Error: kill(" << pid << ", " << sig << ") failed: " << std::strerror(errno) << "\n";
                    return 1;
                }
                std::cout << "[local] sent signal " << sig << " to pid " << pid << "\n";
                return 0;
            }

            if (cmd == "top")
            {
                struct TopEntry
                {
                    long pid = 0;
                    long ppid = 0;
                    char state = '?';
                    std::string command;
                    unsigned long long ticks = 0;
                };
                std::vector<TopEntry> entries;
                for (long pid : numeric_proc_pids())
                {
                    LocalProcStat st;
                    if (!read_proc_stat(pid, st))
                        continue;
                    TopEntry e;
                    e.pid = pid;
                    e.ppid = st.ppid;
                    e.state = st.state;
                    e.command = st.command;
                    e.ticks = st.utime + st.stime;
                    entries.push_back(std::move(e));
                }
                std::sort(entries.begin(), entries.end(),
                          [](const TopEntry& a, const TopEntry& b) { return a.ticks > b.ticks; });
                std::cout << "PID     PPID    STAT  TICKS     COMMAND\n";
                const size_t limit = std::min<size_t>(10, entries.size());
                for (size_t i = 0; i < limit; ++i)
                {
                    const auto& e = entries[i];
                    std::cout << std::left << std::setw(8) << e.pid << std::setw(7) << e.ppid << std::setw(6) << e.state
                              << std::setw(9) << e.ticks << e.command << "\n";
                }
                return 0;
            }

            if (cmd == "info")
            {
                std::cout << "Local process monitor: ps, kill, top\n";
                return 0;
            }

            std::cerr << "Unknown process operation: " << cmd << "\n";
            return 1;
        }

#else
        Result<int> handle_local_process(const Intent&)
        {
            std::cerr << "Local process monitoring requires Linux /proc; use a connected node for process commands.\n";
            return 1;
        }
#endif

        static std::pair<std::string, std::unordered_map<std::string, std::string>>
        map_cli_to_contract(const Intent& intent)
        {
            std::unordered_map<std::string, std::string> args;
            std::string method;

            if (intent.type == IntentType::Filesystem)
            {
                const std::string& cmd = intent.opcode;
                if (cmd == "ls")
                {
                    method = "list";
                    if (!intent.args.empty())
                        args["path"] = intent.args[0];
                    if (intent.flags.count("recursive"))
                        args["recursive"] = "true";
                    if (intent.flags.count("long"))
                        args["long"] = "true";
                }
                else if (cmd == "pwd")
                {
                    method = "realpath";
                    args["path"] = ".";
                }
                else if (cmd == "mkdir")
                {
                    method = "mkdir";
                    if (!intent.args.empty())
                        args["path"] = intent.args[0];
                    if (intent.flags.count("parents"))
                        args["parents"] = "true";
                    if (intent.flags.count("mode"))
                        args["mode"] = intent.flags.at("mode");
                }
                else if (cmd == "rm")
                {
                    method = "remove";
                    if (!intent.args.empty())
                        args["path"] = intent.args[0];
                    if (intent.flags.count("recursive"))
                        args["recursive"] = "true";
                }
                else if (cmd == "cp")
                {
                    method = "copy";
                    if (intent.args.size() >= 2)
                    {
                        args["src"] = intent.args[0];
                        args["dst"] = intent.args[1];
                    }
                    if (intent.flags.count("recursive"))
                        args["recursive"] = "true";
                }
                else if (cmd == "mv")
                {
                    method = "move";
                    if (intent.args.size() >= 2)
                    {
                        args["src"] = intent.args[0];
                        args["dst"] = intent.args[1];
                    }
                }
                else if (cmd == "cat")
                {
                    method = "read";
                    if (!intent.args.empty())
                        args["path"] = intent.args[0];
                }
                else if (cmd == "touch")
                {
                    method = "write";
                    if (!intent.args.empty())
                        args["path"] = intent.args[0];
                    args["text"] = "";
                }
                else if (cmd == "stat")
                {
                    method = "stat";
                    if (!intent.args.empty())
                        args["path"] = intent.args[0];
                }
                else if (cmd == "info")
                {
                    method = "info";
                }
            }
            else if (intent.type == IntentType::Process)
            {
                const std::string& cmd = intent.opcode;
                if (cmd == "ps")
                {
                    method = "ps";
                    if (intent.flags.count("user"))
                        args["user"] = intent.flags.at("user");
                    if (intent.flags.count("all"))
                        args["all"] = "true";
                }
                else if (cmd == "top")
                {
                    method = "top";
                    if (intent.flags.count("delay"))
                        args["delay_ms"] = intent.flags.at("delay");
                    if (intent.flags.count("sort"))
                        args["sort"] = intent.flags.at("sort");
                }
                else if (cmd == "kill")
                {
                    method = "kill";
                    if (!intent.args.empty())
                        args["pid"] = intent.args[0];
                    if (intent.flags.count("signal"))
                        args["signal"] = intent.flags.at("signal");
                    if (intent.flags.count("force"))
                        args["force"] = "true";
                }
                else if (cmd == "exec")
                {
                    method = "exec";
                    if (!intent.args.empty())
                        args["command"] = intent.args[0];
                    if (intent.flags.count("shell"))
                        args["shell"] = "true";
                    if (intent.flags.count("timeout"))
                        args["timeout_ns"] = intent.flags.at("timeout");
                }
                else if (cmd == "info")
                {
                    method = "info";
                }
            }

            // Merge kwargs (key=value args from parser)
            for (const auto& [k, v] : intent.kwargs)
            {
                args[k] = v;
            }

            return {method, args};
        }
    };

    CLIApplication::CLIApplication() : impl_(std::make_unique<Impl>()) {}

    CLIApplication::~CLIApplication() = default;

    Result<int> CLIApplication::run(int argc, char* argv[])
    {
        if (argc < 2)
        {
            return impl_->run_repl();
        }
        std::vector<std::string> args(argv + 1, argv + argc);
        return impl_->run_command(args);
    }

    Result<void> CLIApplication::initialize(const std::string& data_dir)
    {
        return impl_->init(data_dir);
    }

} // namespace smo
