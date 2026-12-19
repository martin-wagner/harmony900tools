# SPDX-License-Identifier: LGPL-2.1-or-later

find_package(Qt6 REQUIRED COMPONENTS Core Widgets)

# ---------------------------------------------------------------------------
# Source locations (house pattern: each test dir defines its own vars)
# ---------------------------------------------------------------------------
set(DOCUMENT_DIR ${CMAKE_SOURCE_DIR}/src/document)
set(LIB_DIR ${CMAKE_SOURCE_DIR}/src/lib)
set(BIN_DIR ${CMAKE_SOURCE_DIR}/src/bin)

add_executable(test_h900
    test_h900.cpp
    ${DOCUMENT_DIR}/files/types/h900.cpp
    ${DOCUMENT_DIR}/files/protocols.cpp
    ${DOCUMENT_DIR}/data/data.cpp
    ${DOCUMENT_DIR}/data/catalogue.cpp
    ${DOCUMENT_DIR}/data/enum.cpp
    ${DOCUMENT_DIR}/data/cmd/activity.cpp
    ${DOCUMENT_DIR}/data/cmd/activityAction.cpp
    ${DOCUMENT_DIR}/data/cmd/base.cpp
    ${DOCUMENT_DIR}/data/cmd/button.cpp
    ${DOCUMENT_DIR}/data/cmd/channel.cpp
    ${DOCUMENT_DIR}/data/cmd/controllerMetadata.cpp
    ${DOCUMENT_DIR}/data/cmd/device.cpp
    ${DOCUMENT_DIR}/data/cmd/id.cpp
    ${DOCUMENT_DIR}/data/cmd/ir.cpp
    ${DOCUMENT_DIR}/data/cmd/irProto.cpp
    ${DOCUMENT_DIR}/data/cmd/numpad.cpp
    ${DOCUMENT_DIR}/data/cmd/powerOnDevice.cpp
    ${DOCUMENT_DIR}/data/cmd/role.cpp
    ${DOCUMENT_DIR}/data/cmd/state.cpp
    ${DOCUMENT_DIR}/data/cmd/statemachine.cpp
    ${DOCUMENT_DIR}/data/cmd/unknownProperty.cpp
    ${DOCUMENT_DIR}/data/cmd/userData.cpp
    ${DOCUMENT_DIR}/data/items/activityJson.cpp
    ${DOCUMENT_DIR}/data/items/button.cpp
    ${DOCUMENT_DIR}/data/items/codeJson.cpp
    ${DOCUMENT_DIR}/data/items/commonJson.cpp
    ${DOCUMENT_DIR}/data/items/deviceJson.cpp
    ${DOCUMENT_DIR}/data/items/irProtoJson.cpp
    ${DOCUMENT_DIR}/data/items/ssIrJson.cpp
    ${LIB_DIR}/undo.cpp
    ${BIN_DIR}/timing.cpp
    ${BIN_DIR}/irProto/code.cpp
    ${BIN_DIR}/irProto/file.cpp
    ${BIN_DIR}/ssIr/file.cpp
)

target_include_directories(test_h900 PRIVATE
    ${CMAKE_SOURCE_DIR}/src
    ${DOCUMENT_DIR}/data
    ${DOCUMENT_DIR}/data/items
    ${CMAKE_BINARY_DIR}/generated # version.h for h900.cpp
    ${CMAKE_SOURCE_DIR}/src_external/zlib      # zlib.h pulled in via config.h -> zip.h
    ${CMAKE_BINARY_DIR}/src_external/zlib      # generated zconf.h
)

target_compile_definitions(test_h900 PRIVATE
    SAMPLE_TESTDATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/testdata"
)

# H900userconfig and CmdCatalogue are Q_OBJECT classes.
set_target_properties(test_h900 PROPERTIES AUTOMOC ON)

target_link_libraries(test_h900 PRIVATE
    GTest::gtest_main
    pugixml::pugixml
    magic_enum::magic_enum
    nlohmann_json::nlohmann_json
    minizip
    Qt6::Core
    Qt6::Widgets
)

gtest_discover_tests(test_h900)