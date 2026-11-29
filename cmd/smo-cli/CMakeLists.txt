add_executable(smo-cli main.cpp cli_application.cpp cli_context.cpp intent_parser.cpp)
target_link_libraries(smo-cli PRIVATE smo_sdk smo_genesis smo_tooling smo_line_editor smo_suite1_classical smo_suite2_modern)
if(WITH_PQC)
    target_link_libraries(smo-cli PRIVATE smo_suite3_purepqc)
endif()
smo_set_warnings(smo-cli)
smo_set_optimisation(smo-cli)
smo_link_dependencies(smo-cli)

# Suppress unused-result warning for system() call and unused functions
target_compile_options(smo-cli PRIVATE -Wno-unused-result -Wno-unused-function -Wno-error)
