# CPack settings for the .deb and .rpm packages: build with -DCMAKE_INSTALL_PREFIX=/usr, then run cpack -G DEB or cpack -G RPM in the
# build folder. A version with a prerelease, such as 0.2.0-alpha.1, is written 0.2.0~alpha.1 for both, which sorts it before 0.2.0.
#
# Each kind has two packages, one for each component of install.cmake: the runtime package, with the library and the licenses, and the
# development package, with the headers, the name of the library without a version and the files of find_package() and pkg-config, which
# needs the runtime package of the same version. Debian names the runtime package after the soname, as its policy says, so the packages of
# two sonames can be installed together, and Fedora names it after the source and adds -devel to the other.

string(REPLACE "-" "~" monero_c_package_version "${MONERO_C_VERSION}")

set(CPACK_PACKAGE_NAME monero-c)
set(CPACK_PACKAGE_VENDOR Libmonero)
set(CPACK_PACKAGE_CONTACT Libmonero)
set(CPACK_PACKAGE_HOMEPAGE_URL https://github.com/libmonero/monero-c)
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "C ABI of monero-cpp for wallets and daemons of Monero")
set(CPACK_PACKAGE_DESCRIPTION "monero-c is a shared library with a C interface to the wallet and the daemon of monero-cpp, for languages that load C libraries.")
set(CPACK_RESOURCE_FILE_LICENSE ${CMAKE_CURRENT_SOURCE_DIR}/LICENSE)
set(CPACK_PACKAGING_INSTALL_PREFIX /usr)

set(CPACK_DEB_COMPONENT_INSTALL ON)
set(CPACK_RPM_COMPONENT_INSTALL ON)
set(CPACK_COMPONENTS_ALL runtime development)

set(CPACK_COMPONENT_RUNTIME_DESCRIPTION "monero-c is a shared library with a C interface to the wallet and the daemon of monero-cpp, for languages that load C libraries. This package has the library.")
set(CPACK_COMPONENT_DEVELOPMENT_DESCRIPTION "This package has the headers, the CMake files and the pkg-config file that a program needs to be built with monero-c, a C interface to the wallet and the daemon of monero-cpp.")

set(CPACK_DEBIAN_PACKAGE_VERSION ${monero_c_package_version})
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
# a library without a version in the soname, such as the one of a build that sets MONERO_C_VERSIONED_SONAME to OFF, is not for a package: the
# development package would have no library to link
set(monero_c_deb_runtime libmonero-c${MONERO_C_SOVERSION})
set(CPACK_DEBIAN_RUNTIME_PACKAGE_NAME ${monero_c_deb_runtime})
set(CPACK_DEBIAN_DEVELOPMENT_PACKAGE_NAME libmonero-c-dev)
set(CPACK_DEBIAN_RUNTIME_PACKAGE_SECTION libs)
set(CPACK_DEBIAN_DEVELOPMENT_PACKAGE_SECTION libdevel)
set(CPACK_DEBIAN_DEVELOPMENT_PACKAGE_DEPENDS "${monero_c_deb_runtime} (= ${monero_c_package_version})")
if (MONERO_C_STATIC_DEPENDENCIES AND CMAKE_SYSTEM_NAME STREQUAL "Linux")
  # the libraries of the system that a static build still links, and libusb, which is built from source and has no package to find
  set(CPACK_DEBIAN_RUNTIME_PACKAGE_DEPENDS "libc6 (>= 2.34), libstdc++6 (>= 12), libgcc-s1, libusb-1.0-0")
else()
  # the packages the library needs are found from the libraries that it links
  set(CPACK_DEBIAN_RUNTIME_PACKAGE_SHLIBDEPS ON)
endif()

set(CPACK_RPM_PACKAGE_VERSION ${monero_c_package_version})
set(CPACK_RPM_FILE_NAME RPM-DEFAULT)
set(CPACK_RPM_PACKAGE_LICENSE MIT)
set(CPACK_RPM_PACKAGE_RELEASE 1)
# the folder of the .pc file belongs to the package filesystem on Fedora and on the systems of Red Hat, and a package that lists it too conflicts
# with it when its mode is not the same
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION /usr/lib/pkgconfig /usr/lib64/pkgconfig)
set(CPACK_RPM_RUNTIME_PACKAGE_NAME monero-c)
set(CPACK_RPM_DEVELOPMENT_PACKAGE_NAME monero-c-devel)
set(CPACK_RPM_RUNTIME_PACKAGE_GROUP "System Environment/Libraries")
set(CPACK_RPM_DEVELOPMENT_PACKAGE_GROUP "Development/Libraries")
set(CPACK_RPM_DEVELOPMENT_PACKAGE_REQUIRES "monero-c = ${monero_c_package_version}-${CPACK_RPM_PACKAGE_RELEASE}")

include(CPack)
