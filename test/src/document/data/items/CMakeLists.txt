# SPDX-License-Identifier: LGPL-2.1-or-later

# ---------------------------------------------------------------------------
# Source locations
# ---------------------------------------------------------------------------
set(ITEMS_DIR ${SRC_DIR}/items)
set(BIN_DIR ${CMAKE_SOURCE_DIR}/src/bin)
set(TEST_DIR ${CMAKE_SOURCE_DIR}/test/src)

# ---------------------------------------------------------------------------
# test_deviceJson
# ---------------------------------------------------------------------------
add_executable(test_deviceJson
    test_deviceJson.cpp
    ${BIN_DIR}/irProto/code.cpp
    ${BIN_DIR}/irProto/file.cpp
    ${BIN_DIR}/ssIr/file.cpp
    ${BIN_DIR}/timing.cpp
    ${ITEMS_DIR}/deviceJson.cpp
    ${ITEMS_DIR}/ssIrJson.cpp
    ${ITEMS_DIR}/codeJson.cpp
    ${SRC_DIR}/enum.cpp
)

target_include_directories(test_deviceJson
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${SRC_DIR}
        ${TEST_DIR}
        ${ITEMS_DIR}
)

target_link_libraries(test_deviceJson
    PRIVATE
        GTest::gtest_main
        magic_enum::magic_enum
        nlohmann_json::nlohmann_json
        Qt6::Core
)

# ---------------------------------------------------------------------------
# test_commonJson (UserInfo, ControllerInfo)
# ---------------------------------------------------------------------------
add_executable(test_commonJson
    test_commonJson.cpp
    ${ITEMS_DIR}/commonJson.cpp
    ${SRC_DIR}/enum.cpp
)

target_include_directories(test_commonJson
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${SRC_DIR}
        ${TEST_DIR}
        ${ITEMS_DIR}
)

target_link_libraries(test_commonJson
    PRIVATE
        GTest::gtest_main
        magic_enum::magic_enum
        nlohmann_json::nlohmann_json
        Qt6::Core
)


# ---------------------------------------------------------------------------
# test_codeJson (binary::Block/TimingStream, irProto::Code/Section)
# ---------------------------------------------------------------------------
add_executable(test_codeJson
    test_codeJson.cpp
    ${ITEMS_DIR}/codeJson.cpp
    ${SRC_DIR}/enum.cpp
    ${BIN_DIR}/timing.cpp
    ${BIN_DIR}/irProto/file.cpp
    ${BIN_DIR}/irProto/code.cpp
)
 
target_include_directories(test_codeJson
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${SRC_DIR}
        ${TEST_DIR}
        ${ITEMS_DIR}
)
 
target_link_libraries(test_codeJson
    PRIVATE
        GTest::gtest_main
        magic_enum::magic_enum
        nlohmann_json::nlohmann_json
        Qt6::Core
)
 
# ---------------------------------------------------------------------------
# test_irProtoJson (binary::irProto:: and dependencies)
# ---------------------------------------------------------------------------
add_executable(test_irProtoJson
    test_irProtoJson.cpp
    ${ITEMS_DIR}/irProtoJson.cpp
    ${SRC_DIR}/enum.cpp
    ${BIN_DIR}/timing.cpp
    ${BIN_DIR}/irProto/file.cpp
)
 
target_include_directories(test_irProtoJson
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${SRC_DIR}
        ${TEST_DIR}
        ${ITEMS_DIR}
)
 
target_link_libraries(test_irProtoJson
    PRIVATE
        GTest::gtest_main
        magic_enum::magic_enum
        nlohmann_json::nlohmann_json
        Qt6::Core
)
 
# ---------------------------------------------------------------------------
# test_ssIrJson (binary::ssIr::, SerialStreamIr)
# depends on codeJson.cpp too: TimingStream (de)serialization is defined there.
# ---------------------------------------------------------------------------
add_executable(test_ssIrJson
    test_ssIrJson.cpp
    ${ITEMS_DIR}/ssIrJson.cpp
    ${ITEMS_DIR}/codeJson.cpp
    ${SRC_DIR}/enum.cpp
    ${BIN_DIR}/timing.cpp
    ${BIN_DIR}/irProto/code.cpp
    ${BIN_DIR}/irProto/file.cpp
    ${BIN_DIR}/ssIr/file.cpp
)
 
target_include_directories(test_ssIrJson
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${SRC_DIR}
        ${TEST_DIR}
        ${ITEMS_DIR}
)
 
target_link_libraries(test_ssIrJson
    PRIVATE
        GTest::gtest_main
        magic_enum::magic_enum
        nlohmann_json::nlohmann_json
        Qt6::Core
)

# ---------------------------------------------------------------------------
# test_activityJson (Activity, Channel, Role)
# depends on deviceJson.cpp too: Activity buttons reuse Button/ButtonType
# (de)serialization defined there.
# ---------------------------------------------------------------------------
add_executable(test_activityJson
    test_activityJson.cpp
    ${BIN_DIR}/irProto/file.cpp
    ${BIN_DIR}/irProto/code.cpp
    ${BIN_DIR}/ssIr/file.cpp
    ${BIN_DIR}/timing.cpp
    ${ITEMS_DIR}/activityJson.cpp
    ${ITEMS_DIR}/deviceJson.cpp
    ${ITEMS_DIR}/ssIrJson.cpp
    ${ITEMS_DIR}/codeJson.cpp
    ${SRC_DIR}/enum.cpp
)

target_include_directories(test_activityJson
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${SRC_DIR}
        ${TEST_DIR}
        ${ITEMS_DIR}
)

target_link_libraries(test_activityJson
    PRIVATE
        GTest::gtest_main
        magic_enum::magic_enum
        nlohmann_json::nlohmann_json
        Qt6::Core
)

# ---------------------------------------------------------------------------
# test_button (Button action-ID parsing on the import path)
# ---------------------------------------------------------------------------
add_executable(test_button
    test_button.cpp
    ${ITEMS_DIR}/button.cpp
    ${SRC_DIR}/enum.cpp
)

target_include_directories(test_button
    PRIVATE
        ${CMAKE_SOURCE_DIR}/src
        ${SRC_DIR}
        ${TEST_DIR}
        ${ITEMS_DIR}
)

target_link_libraries(test_button
    PRIVATE
        GTest::gtest_main
        magic_enum::magic_enum
        Qt6::Core
)

# ---------------------------------------------------------------------------
# add to test suite
# ---------------------------------------------------------------------------
gtest_discover_tests(test_button)
gtest_discover_tests(test_deviceJson)
gtest_discover_tests(test_commonJson)
gtest_discover_tests(test_activityJson)
gtest_discover_tests(test_codeJson)
gtest_discover_tests(test_irProtoJson)
gtest_discover_tests(test_ssIrJson)

