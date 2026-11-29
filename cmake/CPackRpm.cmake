# CPack RPM Generator Configuration for SMO Framework
# Reuses DEB config where possible, adds RPM-specific settings

# ── Package metadata (shared with DEB) ────────────────────────────────
set(CPACK_RPM_PACKAGE_NAME "${CPACK_PACKAGE_NAME}")
set(CPACK_RPM_PACKAGE_VERSION "${CPACK_PACKAGE_VERSION}")
set(CPACK_RPM_PACKAGE_RELEASE "1")
set(CPACK_RPM_PACKAGE_SUMMARY "${CPACK_PACKAGE_DESCRIPTION_SUMMARY}")
set(CPACK_RPM_PACKAGE_DESCRIPTION_FILE "${CMAKE_SOURCE_DIR}/README.md")
set(CPACK_RPM_PACKAGE_LICENSE "Apache-2.0")
set(CPACK_RPM_PACKAGE_VENDOR "${CPACK_PACKAGE_VENDOR}")
set(CPACK_RPM_PACKAGE_URL "${CPACK_PACKAGE_HOMEPAGE_URL}")

# ── File naming ────────────────────────────────────────────────────────
set(CPACK_RPM_FILE_NAME "${CPACK_PACKAGE_NAME}-${CPACK_PACKAGE_VERSION}-${CPACK_RPM_PACKAGE_RELEASE}.${CMAKE_SYSTEM_PROCESSOR}.rpm")

# ── Dependencies (Fedora/RHEL equivalents of DEB deps) ────────────────
# libc6 >= 2.35 -> glibc >= 2.35 (Fedora 39+ has 2.38+)
# openssl3 -> openssl-libs
# systemd -> systemd
# liboqs is linked statically by third_party/liboqs. RPM automatically detects
# actual ELF shared-library dependencies; do not require a second system liboqs.
set(CPACK_RPM_PACKAGE_REQUIRES "glibc >= 2.35, openssl-libs >= 3.0, systemd")

# Suggests (optional deps)
set(CPACK_RPM_PACKAGE_SUGGESTS "docker, docker-compose, openvpn")

# ── Architecture ───────────────────────────────────────────────────────
if(CMAKE_SYSTEM_PROCESSOR STREQUAL "x86_64")
    set(CPACK_RPM_PACKAGE_ARCHITECTURE "x86_64")
elseif(CMAKE_SYSTEM_PROCESSOR STREQUAL "aarch64")
    set(CPACK_RPM_PACKAGE_ARCHITECTURE "aarch64")
else()
    set(CPACK_RPM_PACKAGE_ARCHITECTURE "${CMAKE_SYSTEM_PROCESSOR}")
endif()

# ── Build root and spec file ───────────────────────────────────────────
set(CPACK_RPM_BUILDROOT "%{_tmppath}/%{name}-%{version}-%{release}-buildroot")
# CPack generates its binary spec from the install manifest. packaging/rpm/smo.spec
# is the separate source-RPM recipe, not a CPack binary spec template.
set(CPACK_RPM_SPEC_INSTALL_POST "/usr/lib/rpm/brp-compress || true")

# ── Maintainer/scripts ─────────────────────────────────────────────────
set(CPACK_RPM_PACKAGE_MAINTAINER "${CPACK_PACKAGE_CONTACT}")

# ── Changelog (auto-generated from git) ────────────────────────────────
set(CPACK_RPM_CHANGELOG_FILE "${CMAKE_SOURCE_DIR}/packaging/rpm/changelog")

# ── Debug package ──────────────────────────────────────────────────────
if(CMAKE_BUILD_TYPE MATCHES "^(Debug|RelWithDebInfo)$")
    set(CPACK_RPM_DEBUGINFO_PACKAGE "ON")
    # Must be shorter than the checkout path for debug source relocation.
    set(CPACK_RPM_BUILD_SOURCE_DIRS_PREFIX "/usr/src/debug/smo")
else()
    set(CPACK_RPM_DEBUGINFO_PACKAGE "OFF")
endif()
set(CPACK_STRIP_FILES "")

# ── Compression ────────────────────────────────────────────────────────
set(CPACK_RPM_COMPRESSION_TYPE "zstd")
set(CPACK_RPM_COMPRESSION_LEVEL "19")

# ── File permissions and ownership ─────────────────────────────────────
# Preserve install modes, including executable bits on CLI binaries.

# ── Exclude from package ───────────────────────────────────────────────
# Extend CPack's shared-directory exclusions instead of replacing its defaults.
set(CPACK_RPM_EXCLUDE_FROM_AUTO_FILELIST_ADDITION
    "/usr/lib/cmake;/usr/lib64/cmake;/usr/lib/pkgconfig;/usr/lib64/pkgconfig;/usr/lib/systemd;/usr/lib/systemd/system;/usr/share/licenses;/var;/var/lib")

# ── User/Group for systemd service ─────────────────────────────────────
set(CPACK_RPM_USER "root")
set(CPACK_RPM_GROUP "root")

# ── Enable RPM generator ───────────────────────────────────────────────
list(APPEND CPACK_GENERATOR "RPM")
