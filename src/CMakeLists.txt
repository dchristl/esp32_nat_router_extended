FILE(GLOB_RECURSE app_sources
     ${CMAKE_CURRENT_LIST_DIR}/*.c
     ${CMAKE_CURRENT_LIST_DIR}/*.cpp)

idf_component_register(SRCS ${app_sources} INCLUDE_DIRS "." REQUIRES esp_wireguard)

file(READ "${CMAKE_CURRENT_LIST_DIR}/pages/vpn.html" vpn_html)
string(REPLACE "\\" "\\\\" vpn_html "${vpn_html}")
string(REPLACE "\"" "\\\"" vpn_html "${vpn_html}")
string(REPLACE "\n" "\\n\"\n\"" vpn_html "${vpn_html}")
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/vpn_page.c"
     "const char vpn_page[] = \"${vpn_html}\";\n")
target_sources(${COMPONENT_LIB} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/vpn_page.c")

target_add_binary_data(${COMPONENT_TARGET} "pages/favicon.ico" BINARY)
target_add_binary_data(${COMPONENT_TARGET} "pages/styles-67aa3b0203355627b525be2ea57be7bf.css" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/config.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/result.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/apply.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/scan.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/reset.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/unlock.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/advanced.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/lock.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/clients.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/ota.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/otalog.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/about.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/portmap_start.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/portmap_end.html" TEXT)
target_add_binary_data(${COMPONENT_TARGET} "pages/jquery-8a1045d9cbf50b52a0805c111ba08e94.js" TEXT)