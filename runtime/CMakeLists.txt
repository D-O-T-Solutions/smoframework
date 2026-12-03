# These remaining interface targets are deferred placeholders, not execution owners.
# The active execution graph belongs to core/runtime/engine.
add_subdirectory(scheduler)
# The active worker pool is compiled once by smo::runtime_engine.
add_subdirectory(fsm)
add_subdirectory(audit)
add_subdirectory(recovery)
