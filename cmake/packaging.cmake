# Gói cho Ubuntu: CLI, GUI (khi build được), README và giấy phép. Gimbal giả và thư viện không đóng gói.
set(TOPOTEK_DOC_DIR share/doc/topotek-gimbal)
if(TARGET topotek-cli)
  install(TARGETS topotek-cli RUNTIME DESTINATION bin)
endif()
if(TARGET topotek-gui)
  install(TARGETS topotek-gui RUNTIME DESTINATION bin)
endif()
# NOTICE chứa giấy phép MIT của mã được port: phải đi kèm mọi bản phát hành.
install(FILES README.md NOTICE DESTINATION ${TOPOTEK_DOC_DIR})

set(CPACK_PACKAGE_NAME topotek-gimbal)
set(CPACK_PACKAGE_VERSION ${PROJECT_VERSION})
set(CPACK_PACKAGE_CONTACT "topotek-gimbal maintainers <root@localhost>")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "CLI and Qt GUI for Topotek gimbals over UDP or UART")
set(CPACK_PACKAGE_FILE_NAME topotek-gimbal-${PROJECT_VERSION}-Linux-${CMAKE_SYSTEM_PROCESSOR})
set(CPACK_GENERATOR TGZ DEB)
set(CPACK_STRIP_FILES ON)
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_SECTION utils)
# Thư mục 755 dù máy đóng gói có umask cho nhóm quyền ghi.
set(CPACK_INSTALL_DEFAULT_DIRECTORY_PERMISSIONS
    OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
# Thư viện liên kết được dò từ file chạy; plugin GStreamer nạp lúc chạy nên phải ghi tay.
set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
if(TARGET topotek-gui)
  set(CPACK_DEBIAN_PACKAGE_DEPENDS
      "gstreamer1.0-plugins-base, gstreamer1.0-plugins-good, gstreamer1.0-plugins-bad, gstreamer1.0-libav")
endif()
include(CPack)
