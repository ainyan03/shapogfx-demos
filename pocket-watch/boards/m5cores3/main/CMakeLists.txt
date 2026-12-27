set(BOARD_COMMON "${CMAKE_CURRENT_LIST_DIR}/../../../../boards/m5cores3")
file(GLOB APP_SRCS "${CMAKE_CURRENT_LIST_DIR}/../../../app/*.cpp")

idf_component_register(
    SRCS "${BOARD_COMMON}/main/main.cpp" ${APP_SRCS}
    INCLUDE_DIRS "../../../board_config" "../../../app"
    PRIV_REQUIRES board shapo-gfx
)
