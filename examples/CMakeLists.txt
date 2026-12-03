# Compiled in-tree consumer of the same runtime library used by smo-node.
# This example is not installed as a production CLI or a versioned SDK.
add_executable(smo-runtime-embedding runtime_embedding.cpp)
target_link_libraries(smo-runtime-embedding PRIVATE smo::runtime_engine)
smo_set_warnings(smo-runtime-embedding)
smo_set_optimisation(smo-runtime-embedding)
