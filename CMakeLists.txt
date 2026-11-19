cmake_minimum_required(VERSION 3.28)

project(Warriors VERSION 0.1.0 LANGUAGES CXX)

add_executable(warriors
    src/main.cpp
    src/simulation/scenario.cpp
    src/simulation/simulation.cpp
)
target_compile_features(warriors PRIVATE cxx_std_20)
set_target_properties(warriors PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(warriors PRIVATE src)

include(FetchContent)
FetchContent_Declare(
  EnTT
  GIT_REPOSITORY https://github.com/skypjack/entt.git
  GIT_TAG        v4.0.0
  GIT_SHALLOW    TRUE
)
FetchContent_MakeAvailable(EnTT)
FetchContent_Declare(json
  URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
  URL_HASH SHA256=d6c65aca6b1ed68e7a182f4757257b107ae403032760ed6ef121c9d55e81757d
)
FetchContent_MakeAvailable(json)
add_library(warriors_agents STATIC
    src/agents/basic_agent.cpp
    src/agents/profile.cpp
    src/command/basic_commander.cpp
)
target_compile_features(warriors_agents PUBLIC cxx_std_20)
set_target_properties(warriors_agents PROPERTIES CXX_EXTENSIONS OFF)
target_include_directories(warriors_agents PUBLIC src)
target_link_libraries(warriors_agents PUBLIC EnTT::EnTT)
target_link_libraries(warriors PRIVATE warriors_agents nlohmann_json::nlohmann_json)
string(TOUPPER "${CMAKE_BUILD_TYPE}" WARRIORS_BUILD_TYPE_UPPER)
set(WARRIORS_EFFECTIVE_FLAGS "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_${WARRIORS_BUILD_TYPE_UPPER}}")
target_compile_definitions(warriors PRIVATE
    WARRIORS_VERSION="${PROJECT_VERSION}"
    WARRIORS_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
    WARRIORS_COMPILER="${CMAKE_CXX_COMPILER_ID}-${CMAKE_CXX_COMPILER_VERSION}"
    WARRIORS_BUILD_FLAGS="${WARRIORS_EFFECTIVE_FLAGS}"
)
include(CTest)
if(BUILD_TESTING)
    add_executable(agent_api_test tests/test_agents.cpp)
    target_link_libraries(agent_api_test PRIVATE warriors_agents)
    add_test(NAME agent_api COMMAND agent_api_test)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME model_properties COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_SOURCE_DIR}/tests/test_simulation.py $<TARGET_FILE:warriors>)
endif()

if(MSVC)
    target_compile_options(warriors PRIVATE /W4 /permissive- /utf-8)
    target_compile_options(warriors_agents PRIVATE /W4 /permissive- /utf-8)
elseif(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(warriors PRIVATE -Wall -Wextra -Wpedantic)
    target_compile_options(warriors_agents PRIVATE -Wall -Wextra -Wpedantic)
endif()
