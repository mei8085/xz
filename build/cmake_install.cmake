# Install script for directory: /srv/fb2/mei8085/0994-xz-2-83e65fa2

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "/tmp/xz-install")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "Release")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Install shared libraries without execute permission?
if(NOT DEFINED CMAKE_INSTALL_SO_NO_EXE)
  set(CMAKE_INSTALL_SO_NO_EXE "1")
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "FALSE")
endif()

# Set default install directory permissions.
if(NOT DEFINED CMAKE_OBJDUMP)
  set(CMAKE_OBJDUMP "/usr/bin/objdump")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "liblzma_Development" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib" TYPE STATIC_LIBRARY FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/liblzma.a")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "liblzma_Development" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/include" TYPE DIRECTORY FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/liblzma/api/" FILES_MATCHING REGEX "/[^/]*\\.h$")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "liblzma_Development" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/liblzma/liblzma-targets.cmake")
    file(DIFFERENT _cmake_export_file_changed FILES
         "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/liblzma/liblzma-targets.cmake"
         "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/CMakeFiles/Export/6194817f435e7429e84a3ab7f926109c/liblzma-targets.cmake")
    if(_cmake_export_file_changed)
      file(GLOB _cmake_old_config_files "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/liblzma/liblzma-targets-*.cmake")
      if(_cmake_old_config_files)
        string(REPLACE ";" ", " _cmake_old_config_files_text "${_cmake_old_config_files}")
        message(STATUS "Old export file \"$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/lib/cmake/liblzma/liblzma-targets.cmake\" will be replaced.  Removing files [${_cmake_old_config_files_text}].")
        unset(_cmake_old_config_files_text)
        file(REMOVE ${_cmake_old_config_files})
      endif()
      unset(_cmake_old_config_files)
    endif()
    unset(_cmake_export_file_changed)
  endif()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/cmake/liblzma" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/CMakeFiles/Export/6194817f435e7429e84a3ab7f926109c/liblzma-targets.cmake")
  if(CMAKE_INSTALL_CONFIG_NAME MATCHES "^([Rr][Ee][Ll][Ee][Aa][Ss][Ee])$")
    file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/cmake/liblzma" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/CMakeFiles/Export/6194817f435e7429e84a3ab7f926109c/liblzma-targets-release.cmake")
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "liblzma_Development" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/cmake/liblzma" TYPE FILE FILES
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/liblzma-config.cmake"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/liblzma-config-version.cmake"
    )
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "liblzma_Development" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/lib/pkgconfig" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/liblzma.pc")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "xzdec_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xzdec" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xzdec")
    file(RPATH_CHECK
         FILE "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xzdec"
         RPATH "")
  endif()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE EXECUTABLE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/xzdec")
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xzdec" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xzdec")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "/usr/bin/strip" "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xzdec")
    endif()
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "lzmadec_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmadec" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmadec")
    file(RPATH_CHECK
         FILE "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmadec"
         RPATH "")
  endif()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE EXECUTABLE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/lzmadec")
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmadec" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmadec")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "/usr/bin/strip" "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmadec")
    endif()
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "xzdec_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/man/man1" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/xzdec/xzdec.1")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "xzdec_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/share/man//man1")
                 foreach(L lzmadec)
                     file(CREATE_LINK "xzdec.1"
                                      "${D}/${L}.1"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "lzmainfo_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmainfo" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmainfo")
    file(RPATH_CHECK
         FILE "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmainfo"
         RPATH "")
  endif()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE EXECUTABLE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/lzmainfo")
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmainfo" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmainfo")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "/usr/bin/strip" "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/lzmainfo")
    endif()
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "lzmainfo_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/man/man1" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/lzmainfo/lzmainfo.1")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "lzmainfo_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/share/man//man1")
                 foreach(L )
                     file(CREATE_LINK "lzmainfo.1"
                                      "${D}/${L}.1"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "xz_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xz" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xz")
    file(RPATH_CHECK
         FILE "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xz"
         RPATH "")
  endif()
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE EXECUTABLE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/xz")
  if(EXISTS "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xz" AND
     NOT IS_SYMLINK "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xz")
    if(CMAKE_INSTALL_DO_STRIP)
      execute_process(COMMAND "/usr/bin/strip" "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/xz")
    endif()
  endif()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "xz_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin")
                 foreach(L unxz;xzcat;lzma;unlzma;lzcat)
                     file(CREATE_LINK "xz"
                                      "${D}/${L}"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "xz_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/man/man1" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/xz/xz.1")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "xz_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/share/man//man1")
                 foreach(L unxz;xzcat;lzma;unlzma;lzcat)
                     file(CREATE_LINK "xz.1"
                                      "${D}/${L}.1"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE PROGRAM FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/xzdiff")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE PROGRAM FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/xzgrep")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE PROGRAM FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/xzmore")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/bin" TYPE PROGRAM FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/xzless")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin")
                 foreach(L xzcmp;lzdiff;lzcmp)
                     file(CREATE_LINK "xzdiff"
                                      "${D}/${L}"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin")
                 foreach(L xzegrep;xzfgrep;lzgrep;lzegrep;lzfgrep)
                     file(CREATE_LINK "xzgrep"
                                      "${D}/${L}"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin")
                 foreach(L lzmore)
                     file(CREATE_LINK "xzmore"
                                      "${D}/${L}"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Runtime" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin")
                 foreach(L lzless)
                     file(CREATE_LINK "xzless"
                                      "${D}/${L}"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/man/man1" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/scripts/xzdiff.1")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/share/man//man1")
                 foreach(L xzcmp;lzdiff;lzcmp)
                     file(CREATE_LINK "xzdiff.1"
                                      "${D}/${L}.1"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/man/man1" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/scripts/xzgrep.1")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/share/man//man1")
                 foreach(L xzegrep;xzfgrep;lzgrep;lzegrep;lzfgrep)
                     file(CREATE_LINK "xzgrep.1"
                                      "${D}/${L}.1"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/man/man1" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/scripts/xzmore.1")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/share/man//man1")
                 foreach(L lzmore)
                     file(CREATE_LINK "xzmore.1"
                                      "${D}/${L}.1"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/man/man1" TYPE FILE FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/src/scripts/xzless.1")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "scripts_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  set(D "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/share/man//man1")
                 foreach(L lzless)
                     file(CREATE_LINK "xzless.1"
                                      "${D}/${L}.1"
                                      SYMBOLIC)
                 endforeach()
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "liblzma_Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/doc/xz" TYPE DIRECTORY FILES "/srv/fb2/mei8085/0994-xz-2-83e65fa2/doc/examples")
endif()

if(CMAKE_INSTALL_COMPONENT STREQUAL "Documentation" OR NOT CMAKE_INSTALL_COMPONENT)
  file(INSTALL DESTINATION "${CMAKE_INSTALL_PREFIX}/share/doc/xz" TYPE FILE FILES
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/AUTHORS"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/COPYING"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/COPYING.0BSD"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/COPYING.GPLv2"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/NEWS"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/README"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/THANKS"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/doc/faq.txt"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/doc/history.txt"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/doc/lzma-file-format.txt"
    "/srv/fb2/mei8085/0994-xz-2-83e65fa2/doc/xz-file-format.txt"
    )
endif()

if(CMAKE_INSTALL_COMPONENT)
  set(CMAKE_INSTALL_MANIFEST "install_manifest_${CMAKE_INSTALL_COMPONENT}.txt")
else()
  set(CMAKE_INSTALL_MANIFEST "install_manifest.txt")
endif()

string(REPLACE ";" "\n" CMAKE_INSTALL_MANIFEST_CONTENT
       "${CMAKE_INSTALL_MANIFEST_FILES}")
file(WRITE "/srv/fb2/mei8085/0994-xz-2-83e65fa2/build/${CMAKE_INSTALL_MANIFEST}"
     "${CMAKE_INSTALL_MANIFEST_CONTENT}")
