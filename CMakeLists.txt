cmake_minimum_required(VERSION 3.13)
file(STRINGS "${CMAKE_CURRENT_SOURCE_DIR}/VERSION" APP_VERSION LIMIT_COUNT 1)
project(pbrss VERSION ${APP_VERSION} LANGUAGES C CXX)
# The version shown in Settings and compared with update.json.
add_compile_definitions(APP_VERSION="${APP_VERSION}")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS VERSION)

# packaging/removed-files.txt becomes a C list the app deletes on every start.
set(REMOVED_LIST "${CMAKE_CURRENT_SOURCE_DIR}/packaging/removed-files.txt")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${REMOVED_LIST})
file(STRINGS ${REMOVED_LIST} REMOVED_LINES REGEX "^[^#]")
set(REMOVED_C "")
foreach(l ${REMOVED_LINES})
  string(STRIP "${l}" l)
  if(l)
    string(APPEND REMOVED_C "    \"${l}\",\n")
  endif()
endforeach()
file(WRITE "${CMAKE_BINARY_DIR}/gen/obsolete_files.h.tmp"
     "/* Generated from packaging/removed-files.txt. */\nstatic const char *const obsolete_files[] = {\n${REMOVED_C}};\n")
configure_file("${CMAKE_BINARY_DIR}/gen/obsolete_files.h.tmp" "${CMAKE_BINARY_DIR}/gen/obsolete_files.h" COPYONLY)
include_directories("${CMAKE_BINARY_DIR}/gen")

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

# Platform-independent modules (shared by device and host builds).
set(CORE_SOURCES src/gfx.c src/text.c src/brand.c src/applabel.c src/fonts.c src/i18n.c src/util.c src/store.c src/prefs.c src/notes.c src/stats.c src/tags.c src/charset.c src/charset_tables.c
                 src/html.c src/xml.c src/feed.c src/srcfile.c src/img.c src/net.c src/sync.c src/search.c src/pdf.c src/export.c src/export_cover.c src/sha256.c src/update.c src/whatsnew.c third_party/cjson/cJSON.c
                 third_party/qrcodegen/qrcodegen.c)
set(UI_SOURCES src/icons.c src/ui.c src/ui_list.c src/ui_article.c src/ui_sources.c src/ui_settings.c src/ui_display.c src/ui_reading.c src/ui_stats.c src/ui_qr.c src/ui_note.c src/ui_notes.c src/ui_notes_export.c src/ui_tags.c src/ui_form.c src/ui_files.c src/ui_fonts.c src/ui_search.c src/ui_share.c src/ui_refresh.c src/ui_export.c src/ui_guide.c
    src/ui_filters.c src/ui_report.c src/ui_keywords.c src/ui_headlines.c src/ui_licenses.c src/ui_story.c
    src/ui_pdf_page.c src/ui_book.c)

if(PB_DEVICE)
  # ---- PocketBook device build -------------------------------------------
  set(INKVIEW_INC "${PB_SYSROOT}/usr/local/include")
  set(INKVIEW_LIB "${PB_SYSROOT}/usr/local/lib")

  # HarfBuzz is not in the SDK: compile its single-file amalgamation statically.
  set(HB_DIR "${CMAKE_SOURCE_DIR}/third_party/harfbuzz")
  if(NOT EXISTS "${HB_DIR}/src/harfbuzz.cc")
    message(FATAL_ERROR "HarfBuzz sources missing: run scripts/fetch-deps.sh")
  endif()
  add_library(harfbuzz STATIC "${HB_DIR}/src/harfbuzz.cc")
  target_include_directories(harfbuzz PUBLIC "${HB_DIR}/src")
  set_target_properties(harfbuzz PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON)
  target_compile_definitions(harfbuzz PRIVATE HB_NO_MT HB_NO_PRAGMA_GCC_DIAGNOSTIC_WARNING)
  target_compile_options(harfbuzz PRIVATE -fno-exceptions -fno-rtti -fno-threadsafe-statics -Os)

  add_library(pbcore STATIC ${CORE_SOURCES})
  target_include_directories(pbcore PUBLIC src third_party/cjson third_party/stb third_party/qrcodegen ${INKVIEW_INC} "${PB_SYSROOT}/usr/include/freetype2"
                             "${PB_SYSROOT}/usr/include/fribidi")
  target_compile_definitions(pbcore PUBLIC PB_DEVICE)
  target_link_directories(pbcore PUBLIC ${INKVIEW_LIB})
  # FriBidi and Expat are not used by the firmware itself, so a device may not
  # have them: link them statically. FreeType, curl and zlib are InkView
  # dependencies and always present.
  target_link_libraries(pbcore PUBLIC inkview harfbuzz freetype "${PB_SYSROOT}/usr/lib/libfribidi.a"
                        "${PB_SYSROOT}/usr/lib/libexpat.a" curl z m pthread)

  add_executable(rssreader src/main_device.c ${UI_SOURCES})
  target_link_libraries(rssreader pbcore)
  # libstdc++ is only needed by HarfBuzz; link it statically so the app does
  # not depend on the firmware's C++ runtime version.
  target_link_options(rssreader PRIVATE -static-libstdc++ -Wl,--gc-sections)
  set_target_properties(rssreader PROPERTIES OUTPUT_NAME "rssreader.app" LINKER_LANGUAGE CXX)

  # ARM build of the host test tool (no InkView), run under qemu-arm to check
  # that the device's FreeType/FriBidi plus our HarfBuzz render correctly.
  add_executable(render_text_arm tests/render_text.c src/gfx.c src/text.c src/fonts.c src/util.c)
  target_include_directories(render_text_arm PRIVATE src "${PB_SYSROOT}/usr/include/freetype2"
                             "${PB_SYSROOT}/usr/include/fribidi")
  target_link_libraries(render_text_arm harfbuzz freetype fribidi png z m)

  # Every screen rendered to PNG on ARM (qemu-arm), same as the host tool.
  add_executable(ui_shots_arm tests/ui_shots.c ${CORE_SOURCES} ${UI_SOURCES})
  target_include_directories(ui_shots_arm PRIVATE src third_party/cjson third_party/stb third_party/qrcodegen
                             "${PB_SYSROOT}/usr/include/freetype2" "${PB_SYSROOT}/usr/include/fribidi")
  target_link_libraries(ui_shots_arm harfbuzz freetype fribidi expat curl png z m pthread)
  target_link_options(ui_shots_arm PRIVATE -static-libstdc++)
  set_target_properties(ui_shots_arm PROPERTIES LINKER_LANGUAGE CXX)
  target_compile_definitions(ui_shots_arm PRIVATE SOURCE_DIR="/src")
  target_link_options(render_text_arm PRIVATE -static-libstdc++)
  set_target_properties(render_text_arm PROPERTIES LINKER_LANGUAGE CXX)

  # ARM build of the refresh tool: checks HTTPS with the SDK's libcurl/OpenSSL.
  set(CLI_SOURCES ${CORE_SOURCES})
  list(REMOVE_ITEM CLI_SOURCES src/gfx.c src/text.c src/brand.c src/fonts.c src/pdf.c src/export.c src/export_cover.c)
  add_executable(refresh_cli_arm tests/refresh_cli.c ${CLI_SOURCES})
  target_include_directories(refresh_cli_arm PRIVATE src third_party/cjson third_party/stb third_party/qrcodegen
                             "${PB_SYSROOT}/usr/include/freetype2" "${PB_SYSROOT}/usr/include/fribidi")
  target_link_libraries(refresh_cli_arm harfbuzz freetype fribidi expat curl ssl crypto z m pthread)
  target_link_options(refresh_cli_arm PRIVATE -static-libstdc++)
  set_target_properties(refresh_cli_arm PROPERTIES LINKER_LANGUAGE CXX)

  # ARM build of the update tool: checks downloads and file replacement under qemu-arm.
  add_executable(update_cli_arm tests/update_cli.c src/update.c src/sha256.c src/net.c src/i18n.c src/util.c third_party/cjson/cJSON.c)
  target_include_directories(update_cli_arm PRIVATE src third_party/cjson)
  target_link_libraries(update_cli_arm curl ssl crypto z m pthread)
else()
  # ---- Host build: tests and screenshot renderer ---------------------------
  enable_testing()
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(DEPS REQUIRED IMPORTED_TARGET freetype2 harfbuzz fribidi libpng expat libcurl)

  add_library(pbcore STATIC ${CORE_SOURCES})
  target_include_directories(pbcore PUBLIC src third_party/cjson third_party/stb third_party/qrcodegen)
  find_package(Threads REQUIRED)
  target_link_libraries(pbcore PUBLIC PkgConfig::DEPS z m Threads::Threads)
  target_compile_options(pbcore PRIVATE -Wall -Wextra -Wno-deprecated-declarations)

  add_executable(render_text tests/render_text.c)
  target_link_libraries(render_text pbcore)
  add_executable(ui_shots tests/ui_shots.c ${UI_SOURCES})
  target_link_libraries(ui_shots pbcore)
  target_compile_options(ui_shots PRIVATE -Wall -Wextra)
  target_compile_definitions(ui_shots PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_executable(page_dump tests/page_dump.c)
  target_link_libraries(page_dump pbcore)
  add_executable(refresh_cli tests/refresh_cli.c)
  target_link_libraries(refresh_cli pbcore)
  add_executable(feed_dump tests/feed_dump.c)
  target_link_libraries(feed_dump pbcore)
  add_executable(update_cli tests/update_cli.c)
  target_link_libraries(update_cli pbcore)

  add_executable(test_sync tests/test_sync.c)
  target_link_libraries(test_sync pbcore)
  target_compile_options(test_sync PRIVATE -Wall -Wextra)
  add_test(NAME sync COMMAND sh ${CMAKE_SOURCE_DIR}/tests/run_sync_test.sh $<TARGET_FILE:test_sync>
           ${CMAKE_SOURCE_DIR}/tests/data)

  add_executable(test_text tests/test_text.c)
  target_link_libraries(test_text pbcore)
  add_test(NAME text COMMAND test_text)
  set_tests_properties(text PROPERTIES SKIP_RETURN_CODE 77)

  add_executable(test_export tests/test_export.c)
  target_link_libraries(test_export pbcore)
  target_compile_options(test_export PRIVATE -Wall -Wextra)
  target_compile_definitions(test_export PRIVATE SOURCE_DIR="${CMAKE_SOURCE_DIR}")
  add_test(NAME export COMMAND sh ${CMAKE_SOURCE_DIR}/tests/run_export_test.sh $<TARGET_FILE:test_export>)
  set_tests_properties(export PROPERTIES SKIP_RETURN_CODE 77)

  foreach(t store feed data applabel srcfile)
    add_executable(test_${t} tests/test_${t}.c)
    target_link_libraries(test_${t} pbcore)
    target_compile_options(test_${t} PRIVATE -Wall -Wextra)
    add_test(NAME ${t} COMMAND test_${t} WORKING_DIRECTORY ${CMAKE_SOURCE_DIR})
  endforeach()
endif()
