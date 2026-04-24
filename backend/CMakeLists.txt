cmake_minimum_required(VERSION 3.10)
project(CppDisk)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(cppdisk
    main.cpp
    src/Analyzer.cpp
    src/Utilities.cpp
    src/MountedList.cpp
    src/SessionManager.cpp
    src/Ext2Helper.cpp
    src/UsersHelper.cpp
    src/commands/mkdisk.cpp
    src/commands/rmdisk.cpp
    src/commands/fdisk.cpp
    src/commands/mount.cpp
    src/commands/mkfs.cpp
    src/commands/login.cpp
    src/commands/logout.cpp
    src/commands/cat.cpp
    src/commands/mkgrp.cpp
    src/commands/rmgrp.cpp
    src/commands/mkusr.cpp
    src/commands/rmusr.cpp
    src/commands/chgrp.cpp
    src/commands/mkdir.cpp
    src/commands/mkfile.cpp
    src/reports/mbr_report.cpp
    src/reports/disk_report.cpp
    src/reports/sb_report.cpp
    src/reports/inode_report.cpp
    src/reports/block_report.cpp
    src/reports/bm_inode_report.cpp
    src/reports/bm_block_report.cpp
    src/reports/tree_report.cpp
    src/reports/file_report.cpp
    src/reports/ls_report.cpp
)

target_include_directories(cppdisk PRIVATE
    ${PROJECT_SOURCE_DIR}
    ${PROJECT_SOURCE_DIR}/include
    ${PROJECT_SOURCE_DIR}/external
)

find_package(Threads REQUIRED)
target_link_libraries(cppdisk PRIVATE Threads::Threads stdc++fs)