# =============================================================================
# 《Sliver-Era》构建脚本
# =============================================================================
# 位置：白银纪元/Application/Game/Sliver-Era
#
# 分层契约（与 Engine/Application 其余层一致）：
#   EngineFoundation → EngineSystem → EngineRenderer → 本作
#   本作只链接「已经构建好的」引擎静态库，不拉入任何下层源码。
#
# 外部依赖布局（与 src/ 平级）：
#   external/Engine/x64-<Debug|Release>/
#       include/   Engine 三层的对外头快照（已合并）
#       lib/       EngineFoundation.lib / EngineSystem.lib / EngineRenderer.lib
#       shaders/   渲染层 SPIR-V（随可执行文件同目录部署）
#   版本来源记录在 cmake/引擎版本锁.cmake；配置期核对头快照里的版次锚点哈希，
#   副本被替换或未同步时直接报错。
#
# 用法（工作区根目录，需在 Visual Studio 开发人员环境中执行）：
#   cmake -S . -B out/build/x64-Debug  -G Ninja -DCMAKE_BUILD_TYPE=Debug
#   cmake -S . -B out/build/x64-Release -G Ninja -DCMAKE_BUILD_TYPE=Release
#   cmake --build out/build/x64-Debug
# =============================================================================
cmake_minimum_required(VERSION 3.24)

if(MSVC)
    add_compile_options(/WX-)
endif()

project(sliver_era LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# 导出编译数据库，供 IDE / 语言工具链读取包含路径与宏
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# 本作根目录；项目根（白银纪元）供 Engine/... 与 Application/... 全路径解析
get_filename_component(PROJECT_ROOT_DIR "${CMAKE_CURRENT_SOURCE_DIR}" ABSOLUTE)
# 允许用 -DBYJY_PROJECT_ROOT=... 覆盖（本作脱离原 Application/Game/Sliver-Era 布局独立存放时使用）
if(NOT DEFINED BYJY_PROJECT_ROOT)
    get_filename_component(BYJY_PROJECT_ROOT "${PROJECT_ROOT_DIR}/../../.." ABSOLUTE)
endif()

# =============================================================================
# 0. 链接响应文件 BOM 包装器（MSVC + Ninja 专用）
# =============================================================================
# Ninja 写出的链接响应文件无 BOM，link.exe 按 ANSI 解读中文对象名，
# 链接阶段会报 LNK1104（对象文件名乱码）。用启动器给 @*.rsp 补 BOM 后再调用真实链接器。
if(MSVC AND CMAKE_GENERATOR MATCHES "Ninja" AND CMAKE_VERSION VERSION_GREATER_EQUAL 3.21)
    set(BYJY_LINK_WRAPPER "${BYJY_PROJECT_ROOT}/Engine/EngineFoundation/cmake/link_rsp_bom.ps1")
    find_program(BYJY_POWERSHELL_EXECUTABLE NAMES powershell powershell.exe)
    if(EXISTS "${BYJY_LINK_WRAPPER}" AND BYJY_POWERSHELL_EXECUTABLE)
        set(CMAKE_CXX_LINKER_LAUNCHER
            "${BYJY_POWERSHELL_EXECUTABLE};-NoProfile;-ExecutionPolicy;Bypass;-File;${BYJY_LINK_WRAPPER}")
        message(STATUS "链接响应文件 BOM 包装器已启用：${BYJY_LINK_WRAPPER}")
    else()
        message(WARNING "未找到链接包装器或 PowerShell，中文对象名的链接可能报 LNK1104：${BYJY_LINK_WRAPPER}")
    endif()
endif()

# =============================================================================
# 1. 外部 Engine 副本与版本核对
# =============================================================================
include("${PROJECT_ROOT_DIR}/cmake/引擎版本锁.cmake")
set(SLIVER_ERA_ENGINE_BUNDLE "${PROJECT_ROOT_DIR}/external/Engine")

foreach(_byjy_cfg IN ITEMS Debug Release)
    set(_byjy_bundle_cfg "${SLIVER_ERA_ENGINE_BUNDLE}/x64-${_byjy_cfg}")
    foreach(_byjy_check IN ITEMS include lib shaders)
        if(NOT IS_DIRECTORY "${_byjy_bundle_cfg}/${_byjy_check}")
            message(FATAL_ERROR "外部 Engine 副本缺少 ${_byjy_cfg}/${_byjy_check}：${_byjy_bundle_cfg}/${_byjy_check}")
        endif()
    endforeach()

    # 核对头快照里的版次锚点哈希与本作记录的锁定版本
    foreach(_byjy_layer IN ITEMS EngineFoundation EngineSystem EngineRenderer)
        set(_byjy_token "engine_foundation")
        if("${_byjy_layer}" STREQUAL "EngineSystem")
            set(_byjy_token "engine_system")
        elseif("${_byjy_layer}" STREQUAL "EngineRenderer")
            set(_byjy_token "renderer")
        endif()
        set(_byjy_anchor "${_byjy_bundle_cfg}/include/Engine/${_byjy_layer}/版本锚点.h")
        if(NOT EXISTS "${_byjy_anchor}")
            message(FATAL_ERROR "外部 Engine 副本缺少 ${_byjy_layer} 的版次锚点：${_byjy_anchor}")
        endif()
        file(STRINGS "${_byjy_anchor}" _byjy_stamp_lines REGEX "byjy_stamp_${_byjy_token}_")
        set(_byjy_found "")
        foreach(_byjy_line IN LISTS _byjy_stamp_lines)
            if(_byjy_line MATCHES "byjy_stamp_${_byjy_token}_([0-9a-f]+)")
                set(_byjy_found "${CMAKE_MATCH_1}")
                break()
            endif()
        endforeach()
        if(NOT "${_byjy_found}" STREQUAL "${SLIVER_ERA_LOCK_${_byjy_layer}_${_byjy_cfg}}")
            message(FATAL_ERROR
                "外部 Engine 副本版本与锁定记录不一致（${_byjy_layer} / ${_byjy_cfg}）\n"
                "  副本锚点：${_byjy_found}\n"
                "  锁定记录：${SLIVER_ERA_LOCK_${_byjy_layer}_${_byjy_cfg}}\n"
                "  处理方式：重新从对应版本缓存导出 external/Engine/x64-${_byjy_cfg}，或更新 cmake/引擎版本锁.cmake。")
        endif()
    endforeach()
endforeach()

# 供版本工具记录与锚点注入的分配置路径
foreach(_byjy_cfg IN ITEMS Debug Release)
    set(_byjy_bundle_cfg "${SLIVER_ERA_ENGINE_BUNDLE}/x64-${_byjy_cfg}")
    set(BYJY_ENGINE_SYSTEM_LIB_${_byjy_cfg}     "${_byjy_bundle_cfg}/lib/EngineSystem.lib")
    set(BYJY_ENGINE_FOUNDATION_LIB_${_byjy_cfg} "${_byjy_bundle_cfg}/lib/EngineFoundation.lib")
    set(BYJY_RENDERER_LIB_${_byjy_cfg}          "${_byjy_bundle_cfg}/lib/EngineRenderer.lib")
    set(BYJY_ENGINE_SYSTEM_SNAPSHOT_${_byjy_cfg}     "${_byjy_bundle_cfg}/include")
    set(BYJY_ENGINE_FOUNDATION_SNAPSHOT_${_byjy_cfg} "${_byjy_bundle_cfg}/include")
    set(BYJY_RENDERER_SNAPSHOT_${_byjy_cfg}          "${_byjy_bundle_cfg}/include")
    set(BYJY_RESOLVED_VERSION_EngineFoundation_${_byjy_cfg} "${SLIVER_ERA_LOCK_EngineFoundation_${_byjy_cfg}}")
    set(BYJY_RESOLVED_VERSION_EngineSystem_${_byjy_cfg}     "${SLIVER_ERA_LOCK_EngineSystem_${_byjy_cfg}}")
    set(BYJY_RESOLVED_VERSION_EngineRenderer_${_byjy_cfg}   "${SLIVER_ERA_LOCK_EngineRenderer_${_byjy_cfg}}")
endforeach()

# =============================================================================
# 2. 接入 Engine 聚合层（EngineSystem + EngineFoundation）
# =============================================================================
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/接入下层.cmake")
include("${BYJY_PROJECT_ROOT}/Engine/EngineFoundation/cmake/版本工具.cmake")

set(BYJY_ENGINE_LIB_PATH_DEBUG
    "${BYJY_ENGINE_SYSTEM_LIB_Debug};${BYJY_ENGINE_FOUNDATION_LIB_Debug}")
set(BYJY_ENGINE_LIB_PATH_RELEASE
    "${BYJY_ENGINE_SYSTEM_LIB_Release};${BYJY_ENGINE_FOUNDATION_LIB_Release}")
set(BYJY_ENGINE_LIB_PATH_INCLUDE_DEBUG
    "${BYJY_ENGINE_SYSTEM_SNAPSHOT_Debug};${BYJY_ENGINE_FOUNDATION_SNAPSHOT_Debug}")
set(BYJY_ENGINE_LIB_PATH_INCLUDE_RELEASE
    "${BYJY_ENGINE_SYSTEM_SNAPSHOT_Release};${BYJY_ENGINE_FOUNDATION_SNAPSHOT_Release}")

if("${CMAKE_BUILD_TYPE}" STREQUAL "Release"
   OR "${CMAKE_BUILD_TYPE}" STREQUAL "RelWithDebInfo"
   OR "${CMAKE_BUILD_TYPE}" STREQUAL "MinSizeRel")
    set(BYJY_ENGINE_LIB_PATH "${BYJY_ENGINE_LIB_PATH_RELEASE}")
else()
    set(BYJY_ENGINE_LIB_PATH "${BYJY_ENGINE_LIB_PATH_DEBUG}")
endif()

byjy_jieru_xiaceng(
    "${BYJY_PROJECT_ROOT}/Engine/cmake/对外接口.cmake"
    "BYJY_ENGINE"
    "BYJY_ENGINE_LIB_PATH"
)

foreach(_byjy_pair IN ITEMS "EngineSystem|BYJY_ENGINE_SYSTEM_LIB" "EngineFoundation|BYJY_ENGINE_FOUNDATION_LIB")
    string(REPLACE "|" ";" _byjy_parts "${_byjy_pair}")
    list(GET _byjy_parts 0 _byjy_target)
    list(GET _byjy_parts 1 _byjy_base)
    foreach(_byjy_cfg IN ITEMS Debug Release)
        string(TOUPPER "${_byjy_cfg}" _byjy_cfg_upper)
        set_target_properties(${_byjy_target} PROPERTIES
            IMPORTED_LOCATION_${_byjy_cfg_upper} "${${_byjy_base}_${_byjy_cfg}}")
    endforeach()
    set_target_properties(${_byjy_target} PROPERTIES
        IMPORTED_LOCATION_RELWITHDEBINFO "${${_byjy_base}_Release}"
        IMPORTED_LOCATION_MINSIZEREL "${${_byjy_base}_Release}")
endforeach()

# -----------------------------------------------------------------------------
# 2.1 引擎系统层私有第三方静态库（bullet3 / SDL3）
# -----------------------------------------------------------------------------
# 引擎把 bullet3 与 SDL3 独立成 EngineBullet3.lib / EngineSDL3.lib，不再编入
# EngineSystem.lib；其对外接口只给出「相对库所在目录」的文件名清单
# BYJY_ENGINE_SYSTEM_OUT_LINK_REL。该变量在 byjy_jieru_xiaceng() 的函数作用域内
# 取值，故此处重新 include 同一份对外接口文件（纯数据赋值，重复 include 无副作用），
# 再按当前配置的 Engine 副本库目录逐项展开后显式链接。
include("${BYJY_PROJECT_ROOT}/Engine/cmake/对外接口.cmake")
foreach(_byjy_cfg IN ITEMS Debug Release)
    set(_byjy_third_list "")
    foreach(_byjy_rel IN LISTS BYJY_ENGINE_SYSTEM_OUT_LINK_REL)
        set(_byjy_third_file "${SLIVER_ERA_ENGINE_BUNDLE}/x64-${_byjy_cfg}/lib/${_byjy_rel}")
        if(NOT EXISTS "${_byjy_third_file}")
            message(FATAL_ERROR "外部 Engine 副本缺少第三方静态库：${_byjy_third_file}")
        endif()
        list(APPEND _byjy_third_list "${_byjy_third_file}")
    endforeach()
    set(BYJY_ENGINE_THIRD_LIB_${_byjy_cfg} "${_byjy_third_list}")
endforeach()

if("${CMAKE_BUILD_TYPE}" STREQUAL "Release"
   OR "${CMAKE_BUILD_TYPE}" STREQUAL "RelWithDebInfo"
   OR "${CMAKE_BUILD_TYPE}" STREQUAL "MinSizeRel")
    set(BYJY_ENGINE_THIRD_LIB "${BYJY_ENGINE_THIRD_LIB_Release}")
else()
    set(BYJY_ENGINE_THIRD_LIB "${BYJY_ENGINE_THIRD_LIB_Debug}")
endif()

# =============================================================================
# 3. 接入渲染核心（EngineRenderer）
# =============================================================================
set(BYJY_RENDERER_LIB_PATH_DEBUG   "${BYJY_RENDERER_LIB_Debug}")
set(BYJY_RENDERER_LIB_PATH_RELEASE "${BYJY_RENDERER_LIB_Release}")
set(BYJY_RENDERER_LIB_PATH_INCLUDE_DEBUG   "${BYJY_RENDERER_SNAPSHOT_Debug}")
set(BYJY_RENDERER_LIB_PATH_INCLUDE_RELEASE "${BYJY_RENDERER_SNAPSHOT_Release}")

if("${CMAKE_BUILD_TYPE}" STREQUAL "Release"
   OR "${CMAKE_BUILD_TYPE}" STREQUAL "RelWithDebInfo"
   OR "${CMAKE_BUILD_TYPE}" STREQUAL "MinSizeRel")
    set(BYJY_RENDERER_LIB_PATH "${BYJY_RENDERER_LIB_PATH_RELEASE}")
else()
    set(BYJY_RENDERER_LIB_PATH "${BYJY_RENDERER_LIB_PATH_DEBUG}")
endif()

byjy_jieru_xiaceng(
    "${BYJY_PROJECT_ROOT}/Engine/EngineRenderer/cmake/对外接口.cmake"
    "BYJY_RENDERER"
    "BYJY_RENDERER_LIB_PATH"
)

foreach(_byjy_cfg IN ITEMS Debug Release)
    string(TOUPPER "${_byjy_cfg}" _byjy_cfg_upper)
    set_target_properties(EngineRenderer PROPERTIES
        IMPORTED_LOCATION_${_byjy_cfg_upper} "${BYJY_RENDERER_LIB_${_byjy_cfg}}")
endforeach()
set_target_properties(EngineRenderer PROPERTIES
    IMPORTED_LOCATION_RELWITHDEBINFO "${BYJY_RENDERER_LIB_Release}"
    IMPORTED_LOCATION_MINSIZEREL "${BYJY_RENDERER_LIB_Release}")

# 记录本层构建时使用的下层版本（供后续层或工具判断版本新鲜度）
byjy_banben_jilu("${CMAKE_BINARY_DIR}")

# =============================================================================
# 4. 头快照接入与本作源码头完整性校验
# =============================================================================
set(BYJY_CORE_SNAPSHOT "$<IF:$<CONFIG:Debug>,${BYJY_ENGINE_FOUNDATION_SNAPSHOT_Debug},${BYJY_ENGINE_FOUNDATION_SNAPSHOT_Release}>")
set(BYJY_SYSTEM_SNAPSHOT "$<IF:$<CONFIG:Debug>,${BYJY_ENGINE_SYSTEM_SNAPSHOT_Debug},${BYJY_ENGINE_SYSTEM_SNAPSHOT_Release}>")
set(BYJY_RENDERER_SNAPSHOT "$<IF:$<CONFIG:Debug>,${BYJY_RENDERER_SNAPSHOT_Debug},${BYJY_RENDERER_SNAPSHOT_Release}>")

foreach(_byjy_cfg IN ITEMS Debug Release)
    foreach(_byjy_pair IN ITEMS
            "EngineFoundation|BYJY_ENGINE_FOUNDATION_SNAPSHOT"
            "EngineSystem|BYJY_ENGINE_SYSTEM_SNAPSHOT"
            "EngineRenderer|BYJY_RENDERER_SNAPSHOT")
        string(REPLACE "|" ";" _byjy_parts "${_byjy_pair}")
        list(GET _byjy_parts 0 _byjy_layer)
        list(GET _byjy_parts 1 _byjy_base)
        byjy_jiaoyan_xiacengtou("Sliver-Era(${_byjy_cfg})" "${${_byjy_base}_${_byjy_cfg}}" "${_byjy_layer}"
            "${PROJECT_ROOT_DIR}/src")
    endforeach()
endforeach()

# 本作包含根：外部 Engine 头快照在前、项目根在后（工程内一律写 Engine/... 全路径）
set(BYJY_APP_INC
    "${BYJY_CORE_SNAPSHOT}"
    "${BYJY_SYSTEM_SNAPSHOT}"
    "${BYJY_RENDERER_SNAPSHOT}"
    "${BYJY_PROJECT_ROOT}"
)

# =============================================================================
# 5. 渲染层着色器部署
# =============================================================================
foreach(_byjy_cfg IN ITEMS Debug Release)
    set(BYJY_RENDERER_SHADERS_${_byjy_cfg} "${SLIVER_ERA_ENGINE_BUNDLE}/x64-${_byjy_cfg}/shaders")
endforeach()
set(BYJY_RENDERER_SHADERS
    "$<IF:$<CONFIG:Debug>,${BYJY_RENDERER_SHADERS_Debug},${BYJY_RENDERER_SHADERS_Release}>")

# =============================================================================
# 6. 本作可执行文件
# =============================================================================
file(GLOB_RECURSE SLIVER_ERA_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_ROOT_DIR}/src/*.cpp"
    "${PROJECT_ROOT_DIR}/src/*.c"
)
if(NOT SLIVER_ERA_SOURCES)
    message(FATAL_ERROR "src/ 下没有源文件")
endif()

add_executable(sliver_era ${SLIVER_ERA_SOURCES})
target_include_directories(sliver_era PRIVATE
    ${BYJY_APP_INC}
    "${PROJECT_ROOT_DIR}/src"
    # SDL3 头（鼠标相对模式与输入聚合器完整定义所需；随引擎源码仓提供）
    "${BYJY_PROJECT_ROOT}/Engine/EngineSystem/external/SDL3/include"
)
target_link_libraries(sliver_era PRIVATE
    EngineFoundation EngineSystem EngineRenderer
    ${BYJY_ENGINE_THIRD_LIB}
)

if(MSVC)
    # /utf-8：源码与执行字符集统一 UTF-8（工程文件名、标识符、文案均含中文）
    target_compile_options(sliver_era PRIVATE /MP /utf-8)
    target_compile_definitions(sliver_era PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# 产物：<构建目录>/bin/SliverEra.exe（$<0:> 阻止多配置生成器追加配置子目录）
set_target_properties(sliver_era PROPERTIES
    OUTPUT_NAME "SliverEra"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>"
)

# 运行时资产：每次构建后复制到可执行文件同目录（配置、后续的关卡/角色资产）
add_custom_command(TARGET sliver_era POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PROJECT_ROOT_DIR}/assets"
            "$<TARGET_FILE_DIR:sliver_era>/assets"
    COMMENT "部署游戏资产 → $<TARGET_FILE_DIR:sliver_era>/assets"
    VERBATIM
)

# 着色器随可执行文件同目录部署
add_custom_command(TARGET sliver_era POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${BYJY_RENDERER_SHADERS}"
            "$<TARGET_FILE_DIR:sliver_era>/shaders"
    COMMENT "部署渲染层着色器 → $<TARGET_FILE_DIR:sliver_era>/shaders"
    VERBATIM
)

# =============================================================================
# 7. GTest 测试可执行文件（SilverTester 协议）
# =============================================================================
set(GTEST_ROOT "${PROJECT_ROOT_DIR}/external/googletest/googletest")
add_library(silver_era_gtest STATIC
    "${GTEST_ROOT}/src/gtest-all.cc"
)
target_include_directories(silver_era_gtest PUBLIC
    "${GTEST_ROOT}/include"
    "${GTEST_ROOT}"
)
if(MSVC)
    target_compile_options(silver_era_gtest PRIVATE /MP /utf-8)
    target_compile_definitions(silver_era_gtest PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()

# 测试可执行文件复用 src 下除 App 外的模块源码（自检函数所在），用例位于 tests/src
file(GLOB_RECURSE SLIVER_ERA_TEST_LIB_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_ROOT_DIR}/src/*.cpp"
)
list(FILTER SLIVER_ERA_TEST_LIB_SOURCES EXCLUDE REGEX "/src/App/")
file(GLOB_RECURSE SLIVER_ERA_TEST_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_ROOT_DIR}/tests/src/*.cpp"
)
if(NOT SLIVER_ERA_TEST_SOURCES)
    message(FATAL_ERROR "tests/src 下没有测试源文件")
endif()

add_executable(SilverEraTests ${SLIVER_ERA_TEST_LIB_SOURCES} ${SLIVER_ERA_TEST_SOURCES})
target_include_directories(SilverEraTests PRIVATE
    ${BYJY_APP_INC}
    "${PROJECT_ROOT_DIR}/src"
    "${BYJY_PROJECT_ROOT}/Engine/EngineSystem/external/SDL3/include"
)
target_link_libraries(SilverEraTests PRIVATE
    silver_era_gtest
    EngineFoundation EngineSystem EngineRenderer
    ${BYJY_ENGINE_THIRD_LIB}
)
if(MSVC)
    target_compile_options(SilverEraTests PRIVATE /MP /utf-8)
    target_compile_definitions(SilverEraTests PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
set_target_properties(SilverEraTests PROPERTIES
    OUTPUT_NAME "SilverEraTests"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>"
)
# 测试运行需要配置资产（游戏配置 / 光照 / 外观等），与游戏同目录部署
add_custom_command(TARGET SilverEraTests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PROJECT_ROOT_DIR}/assets"
            "$<TARGET_FILE_DIR:SilverEraTests>/assets"
    COMMENT "部署测试资产 → $<TARGET_FILE_DIR:SilverEraTests>/assets"
    VERBATIM
)

# 运行时 GTest 可执行文件：链接全部模块与 App（除主程序入口），覆盖渲染 / UI / 主循环自检
file(GLOB_RECURSE SLIVER_ERA_RUNTIME_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_ROOT_DIR}/src/*.cpp"
)
list(FILTER SLIVER_ERA_RUNTIME_SOURCES EXCLUDE REGEX "/src/App/主程序\\.cpp$")
file(GLOB_RECURSE SLIVER_ERA_RUNTIME_TEST_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_ROOT_DIR}/tests/runtime/*.cpp"
)
if(NOT SLIVER_ERA_RUNTIME_TEST_SOURCES)
    message(FATAL_ERROR "tests/runtime 下没有测试源文件")
endif()

add_executable(SilverEraRuntimeTests ${SLIVER_ERA_RUNTIME_SOURCES} ${SLIVER_ERA_RUNTIME_TEST_SOURCES})
target_include_directories(SilverEraRuntimeTests PRIVATE
    ${BYJY_APP_INC}
    "${PROJECT_ROOT_DIR}/src"
    "${BYJY_PROJECT_ROOT}/Engine/EngineSystem/external/SDL3/include"
)
target_link_libraries(SilverEraRuntimeTests PRIVATE
    silver_era_gtest
    EngineFoundation EngineSystem EngineRenderer
    ${BYJY_ENGINE_THIRD_LIB}
)
if(MSVC)
    target_compile_options(SilverEraRuntimeTests PRIVATE /MP /utf-8)
    target_compile_definitions(SilverEraRuntimeTests PRIVATE _CRT_SECURE_NO_WARNINGS NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
set_target_properties(SilverEraRuntimeTests PROPERTIES
    OUTPUT_NAME "SilverEraRuntimeTests"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin/$<0:>"
)
add_custom_command(TARGET SilverEraRuntimeTests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PROJECT_ROOT_DIR}/assets"
            "$<TARGET_FILE_DIR:SilverEraRuntimeTests>/assets"
    COMMENT "部署运行时测试资产 → $<TARGET_FILE_DIR:SilverEraRuntimeTests>/assets"
    VERBATIM
)
add_custom_command(TARGET SilverEraRuntimeTests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${BYJY_RENDERER_SHADERS}"
            "$<TARGET_FILE_DIR:SilverEraRuntimeTests>/shaders"
    COMMENT "部署运行时测试着色器 → $<TARGET_FILE_DIR:SilverEraRuntimeTests>/shaders"
    VERBATIM
)
