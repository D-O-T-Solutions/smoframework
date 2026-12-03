#include "core/runtime/runtime_kernel_service.hpp"

namespace smo::runtime {

    RuntimeKernelService::RuntimeKernelService(EventBus& event_bus, OutputManager& output_mgr)
        : owned_(std::make_unique<OwnedDependencies>()), dispatcher_(owned_->dispatcher),
          plan_resolver_(owned_->plan_resolver), kernel_(event_bus, output_mgr, dispatcher_, plan_resolver_),
          bridge_(kernel_, dispatcher_)
    {
    }

    RuntimeKernelService::RuntimeKernelService(Dependencies deps)
        : dispatcher_(deps.dispatcher), plan_resolver_(deps.plan_resolver),
          kernel_(deps.event_bus, deps.output_mgr, dispatcher_, plan_resolver_), bridge_(kernel_, dispatcher_)
    {
    }

    Result<void> RuntimeKernelService::initialize()
    {
        return {};
    }

    void RuntimeKernelService::tick(int64_t now_ns)
    {
        (void)now_ns;
        // No periodic tick needed for runtime kernel currently
    }

    void RuntimeKernelService::shutdown()
    {
        // Nothing to do for now
    }

} // namespace smo::runtime
