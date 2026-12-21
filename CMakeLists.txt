cmake_minimum_required(VERSION 3.13)
project(pbrss C CXX)

set(CMAKE_C_STANDARD 99)
set(CMAKE_C_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

if(PB_DEVICE)
  # ---- PocketBook device build -------------------------------------------
  set(INKVIEW_INC "${PB_SYSROOT}/usr/local/include")
  set(INKVIEW_LIB "${PB_SYSROOT}/usr/local/lib")

  add_executable(rssreader src/main_device.c)
  target_include_directories(rssreader PRIVATE ${INKVIEW_INC})
  target_link_directories(rssreader PRIVATE ${INKVIEW_LIB})
  target_link_libraries(rssreader inkview)
  set_target_properties(rssreader PROPERTIES OUTPUT_NAME "rssreader.app")
else()
  # ---- Host build: tests and screenshot renderer ---------------------------
  enable_testing()
endif()
