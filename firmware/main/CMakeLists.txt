# SPDX-License-Identifier: AGPL-3.0-or-later
idf_component_register(SRCS "main.cpp" "web.c" INCLUDE_DIRS "../.."
    PRIV_REQUIRES cardputer_adv esp_http_server esp_wifi esp_netif esp_event
                  esp_timer esp_system esp_hw_support bootloader_support nvs_flash)
set(root "${CMAKE_CURRENT_LIST_DIR}/../..")
set(archive "${CMAKE_CURRENT_BINARY_DIR}/source.zip")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${root}/web/sources.txt")
file(STRINGS "${root}/web/sources.txt" inputs)
list(TRANSFORM inputs PREPEND "${root}/")
add_custom_command(OUTPUT "${archive}" COMMAND "${PYTHON}" "${root}/web/source.py" "${archive}"
    DEPENDS ${inputs} VERBATIM)
target_add_binary_data(${COMPONENT_LIB} "${archive}" BINARY)
target_add_binary_data(${COMPONENT_LIB} "${root}/web/index.html" BINARY)
