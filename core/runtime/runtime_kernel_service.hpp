#pragma once

#include "core/runtime/output_manager.hpp"
#include "core/runtime/runtime_kernel.hpp"
#include "core/runtime/runtime_bridge.hpp"
#include "core/runtime/dispatcher.hpp"
#include "core/runtime/event_bus.hpp"
#include "core/errors/error.hpp"

#include <memory>

namespace smo::runtime {

    // Owns the execution graph at the runtime layer. Event delivery and output
    // collection stay caller-owned; transport, policy and daemon resources are
    // composed by their existing owners outside this service.
    class RuntimeKernelService
    {
    public:
        struct Dependencies
        {
            EventBus& event_bus;
            OutputManager& output_mgr;
            Dispatcher& dispatcher;
            PlanResolver& plan_resolver;
        };

        // Canonical composition: own one dispatcher/resolver/kernel/bridge graph.
        // The event bus and output manager must outlive this service.
        RuntimeKernelService(EventBus& event_bus, OutputManager& output_mgr);

        // Borrowed composition for existing callers. Every supplied dependency
        // must outlive this service; no ownership is transferred.
        RuntimeKernelService(Dependencies deps);

        Result<void> initialize();
        void tick(int64_t now_ns);
        void shutdown();

        // Registration and execution use the same graph in either composition.
        Dispatcher& dispatcher() { return dispatcher_; }
        RuntimeKernel& kernel() { return kernel_; }
        RuntimeBridge& bridge() { return bridge_; }

    private:
        struct OwnedDependencies
        {
            Dispatcher dispatcher;
            PlanResolver plan_resolver;
        };

        // Declaration order keeps owned dependencies alive until after the
        // kernel and bridge are destroyed. Null only in borrowed composition.
        std::unique_ptr<OwnedDependencies> owned_;
        Dispatcher& dispatcher_;
        PlanResolver& plan_resolver_;
        RuntimeKernel kernel_;
        RuntimeBridge bridge_;
    };

} // namespace smo::runtime
