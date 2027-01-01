cmake_minimum_required(VERSION 3.16)
project(Banner VERSION 0.1.0 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
include(CTest)
if(BUILD_TESTING)
  add_executable(banner_tests src/shared/tests.cpp)
  add_test(NAME settings COMMAND banner_tests)
endif()
if(WIN32)
  add_executable(Banner WIN32 src/windows/Banner.cpp)
  target_link_libraries(Banner PRIVATE gdiplus iphlpapi ws2_32 comdlg32 ole32 uuid shell32 user32 gdi32)
  install(TARGETS Banner DESTINATION .)
  add_executable(BannerImages WIN32 src/windows/ImageService.cpp)
  target_include_directories(BannerImages PRIVATE src/shared)
  target_link_libraries(BannerImages PRIVATE gdiplus iphlpapi ws2_32 advapi32)
  if(CMAKE_SIZEOF_VOID_P EQUAL 8)
    find_program(INNO_COMPILER NAMES ISCC.exe HINTS "C:/Program Files/Inno Setup 7" "C:/Program Files (x86)/Inno Setup 6")
    if(INNO_COMPILER)
      add_custom_target(inno
        COMMAND "${INNO_COMPILER}" /Qp "/DMyAppVersion=${PROJECT_VERSION}"
                "/DBinDir=$<TARGET_FILE_DIR:Banner>" "${CMAKE_SOURCE_DIR}/src/windows/Banner.iss"
        DEPENDS Banner BannerImages VERBATIM)
    endif()
    add_custom_target(msi
      COMMAND "${CMAKE_BINARY_DIR}/wix/wix.exe" build -arch x64
              -ext WixToolset.UI.wixext
              -d "Bin=$<TARGET_FILE_DIR:Banner>"
              -out "${CMAKE_BINARY_DIR}/Banner-0.1.0-preview.3-x64.msi"
              "${CMAKE_SOURCE_DIR}/src/windows/Banner.wxs"
      WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/wix"
      DEPENDS Banner BannerImages VERBATIM)
  endif()
  set(CPACK_GENERATOR ZIP)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
  find_package(PkgConfig REQUIRED)
  pkg_check_modules(GTK REQUIRED IMPORTED_TARGET gtk+-x11-3.0)
  add_executable(Banner src/linux/Banner.cpp)
  target_link_libraries(Banner PRIVATE PkgConfig::GTK)
  install(TARGETS Banner DESTINATION bin)
  install(FILES src/linux/banner.desktop DESTINATION /etc/xdg/autostart)
  install(FILES src/linux/banner-image.service DESTINATION /lib/systemd/system)
  install(FILES src/linux/banner.conf DESTINATION lib/sysusers.d)
  set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
  set(CPACK_DEBIAN_PACKAGE_MAINTAINER "BSJOps")
  set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
  set(CPACK_GENERATOR DEB)
else()
  message(FATAL_ERROR "Banner requires Windows or Linux")
endif()
target_include_directories(Banner PRIVATE src/shared)
add_test(NAME snapshot COMMAND Banner --render)
include(CPack)
