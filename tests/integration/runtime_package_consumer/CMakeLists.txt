cmake_minimum_required(VERSION 3.20)
project(SmoRuntimePackageConsumer LANGUAGES CXX)

find_package(SmoRuntimeEngine CONFIG REQUIRED)
add_executable(runtime_package_consumer main.cpp)
set_target_properties(runtime_package_consumer PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(runtime_package_consumer PRIVATE smo::runtime_engine smo::listener_bindings)

enable_testing()
add_test(NAME runtime_package_consumer COMMAND runtime_package_consumer)
set_tests_properties(runtime_package_consumer PROPERTIES LABELS smo)
