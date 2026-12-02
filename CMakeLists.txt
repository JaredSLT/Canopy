cmake_minimum_required(VERSION 3.20)
project(canopy C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

set(CDK_ROOT "/home/deckardcain/Desktop/cdk-5.0-20260119" CACHE PATH "CDK 5.0 tree. Do not modify it.")
set(VPD_CSV "/home/deckardcain/Desktop/Weed/VPD.csv" CACHE FILEPATH "VPD chart used by the oracle test")

find_package(PkgConfig REQUIRED)
pkg_check_modules(CURL REQUIRED IMPORTED_TARGET libcurl)
pkg_check_modules(SQLITE3 REQUIRED IMPORTED_TARGET sqlite3)

add_library(cjson STATIC third_party/cJSON/cJSON.c)
target_include_directories(cjson PUBLIC third_party/cJSON)
target_compile_options(cjson PRIVATE -w)

set(CANOPY_WARN -Wall -Wextra -Wpedantic -Werror)

file(GLOB DOMAIN_SRC CONFIGURE_DEPENDS src/domain/*.c)
file(GLOB APP_SRC CONFIGURE_DEPENDS src/app/*.c)
file(GLOB RECIPE_SRC CONFIGURE_DEPENDS src/recipe/*.c)
file(GLOB COST_SRC CONFIGURE_DEPENDS src/cost/*.c)
file(GLOB AUTH_SRC CONFIGURE_DEPENDS src/auth/*.c)
file(GLOB HA_SRC CONFIGURE_DEPENDS src/ha/*.c)
list(FILTER HA_SRC EXCLUDE REGEX ".*/curl_transport\\.c$")
file(GLOB LOGD_SRC CONFIGURE_DEPENDS src/logd/*.c)
list(FILTER LOGD_SRC EXCLUDE REGEX ".*/logd_main\\.c$")

add_library(canopy_core STATIC
    ${DOMAIN_SRC} ${APP_SRC} ${RECIPE_SRC} ${COST_SRC} ${AUTH_SRC} ${HA_SRC} ${LOGD_SRC})
target_include_directories(canopy_core PUBLIC include)
target_compile_options(canopy_core PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy_core PUBLIC m crypto cjson)

file(GLOB STORE_SRC CONFIGURE_DEPENDS src/store/*.c)
add_library(canopy_store STATIC ${STORE_SRC})
target_include_directories(canopy_store PUBLIC include)
target_compile_options(canopy_store PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy_store PUBLIC canopy_core PkgConfig::SQLITE3)

file(GLOB UI_SRC CONFIGURE_DEPENDS src/ui/*.c)
list(FILTER UI_SRC EXCLUDE REGEX ".*/cdk_shell\\.c$")
add_library(canopy_ui STATIC ${UI_SRC})
target_include_directories(canopy_ui PUBLIC include)
target_include_directories(canopy_ui PRIVATE src/ui)
target_compile_options(canopy_ui PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy_ui PUBLIC canopy_core)

add_library(canopy_curl STATIC src/ha/curl_transport.c)
target_compile_options(canopy_curl PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy_curl PUBLIC canopy_core PkgConfig::CURL)

add_library(canopy_host STATIC
    src/host/cert.c
    src/host/serve.c
    src/host/run.c
    src/host/spawn.c
    src/client/frame.c
    src/client/link.c
    src/client/client_config.c
    src/client/api.c)
target_include_directories(canopy_host PUBLIC include)
target_include_directories(canopy_host PRIVATE src/host)
target_compile_options(canopy_host PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy_host PUBLIC canopy_store canopy_curl ssl crypto)

add_executable(canopy
    src/tui_main.c
    src/present/labels.c
    src/tui/tui.c
    src/tui/tui_kit.c
    src/tui/tui_nav.c
    src/tui/tui_setup.c
    src/tui/tui_logs.c
    src/tui/tui_admin.c
    src/gui/gui_stub.c)
target_include_directories(canopy SYSTEM PRIVATE "${CDK_ROOT}/include")
target_include_directories(canopy PRIVATE src/tui)
target_compile_options(canopy PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy PRIVATE canopy_host
    "${CDK_ROOT}/libcdk.a" ncurses tinfo)

add_executable(canopy-logd src/logd/logd_main.c)
target_compile_options(canopy-logd PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy-logd PRIVATE canopy_store canopy_curl)

if(NOT EXISTS "${CMAKE_SOURCE_DIR}/src/store/store_bind.c")
    set_target_properties(canopy canopy-logd PROPERTIES EXCLUDE_FROM_ALL TRUE)
endif()

file(GLOB FAKE_SRC CONFIGURE_DEPENDS tests/fakes/*.c)
add_library(canopy_fakes STATIC ${FAKE_SRC})
target_include_directories(canopy_fakes PUBLIC tests/fakes include)
target_compile_options(canopy_fakes PRIVATE ${CANOPY_WARN})
target_link_libraries(canopy_fakes PUBLIC canopy_core)

enable_testing()

file(GLOB_RECURSE TEST_SRC CONFIGURE_DEPENDS
    tests/domain/*.c
    tests/recipe/*.c
    tests/auth/*.c
    tests/cost/*.c
    tests/ha/*.c
    tests/logd/*.c
    tests/ui/*.c
    tests/store/*.c
    tests/app/*.c)

foreach(src ${TEST_SRC})
    get_filename_component(name ${src} NAME_WE)
    add_executable(${name} ${src})
    target_include_directories(${name} PRIVATE tests include tests/fakes)
    target_compile_definitions(${name} PRIVATE
        CANOPY_VPD_CSV="${VPD_CSV}"
        CANOPY_DATA_DIR="${CMAKE_SOURCE_DIR}/data")
    target_compile_options(${name} PRIVATE ${CANOPY_WARN})
    target_link_libraries(${name} PRIVATE canopy_fakes)
    if(src MATCHES "/store/")
        target_link_libraries(${name} PRIVATE canopy_store)
    endif()
    if(src MATCHES "/ui/")
        target_link_libraries(${name} PRIVATE canopy_ui)
    endif()
    if(name MATCHES "curl")
        target_link_libraries(${name} PRIVATE canopy_curl)
    endif()
    if(name STREQUAL "test_tls")
        target_link_libraries(${name} PRIVATE canopy_host)
    endif()
    add_test(NAME ${name} COMMAND ${name})
endforeach()

add_test(NAME line_cap COMMAND /bin/sh "${CMAKE_SOURCE_DIR}/tests/line_cap.sh")
