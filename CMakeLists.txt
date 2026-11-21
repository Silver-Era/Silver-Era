# =============================================================================
# 《Sliver-Era》构建脚本
# =============================================================================
# 位置：白银纪元/Application/Game/Sliver-Era
#
# 分层契约（与 Engine/Application 其余层一致）：
#   EngineFoundation → EngineSystem → EngineRenderer → 本作
#   本作只链接「已经构建好的」引擎静态库，不拉入任何下层源码；
#   引擎版本由 Engine/版本锁.cmake 锁定，本作再用 cmake/引擎版本锁.cmake 复核，
#   防止引擎下层迭代时本作被意外带入不兼容版本。
#
# 版本解析（cmake/版本工具.cmake）：
#   锁空   → 跟随 Engine/<层>/out/build/x64-<配置> 的最新构建树
#   锁非空 → 取 Engine/版本缓存/<层>/x64-<配置>/<版本哈希>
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
get_filename_component(BYJY_PROJECT_ROOT "${PROJECT_ROOT_DIR}/../../.." ABSOLUTE)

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
# 1. 引擎版本锁复核
# =============================================================================
# 本作显式声明所依赖的引擎六条版本；与 Engine/版本锁.cmake 不一致即拒绝配置。
# 这样引擎下层升级时，本作不会被静默带入新版本，必须先显式更新本文件再重新验证。
set(BYJY_ENGINE_LOCK_FILE "${BYJY_PROJECT_ROOT}/Engine/版本锁.cmake")
if(NOT EXISTS "${BYJY_ENGINE_LOCK_FILE}")
    message(FATAL_ERROR "找不到引擎版本锁：${BYJY_ENGINE_LOCK_FILE}")
endif()
include("${PROJECT_ROOT_DIR}/cmake/引擎版本锁.cmake")
include("${BYJY_ENGINE_LOCK_FILE}")

foreach(_byjy_layer IN ITEMS EngineFoundation EngineSystem EngineRenderer)
    foreach(_byjy_cfg IN ITEMS Debug Release)
        set(_byjy_expected "${SLIVER_ERA_LOCK_${_byjy_layer}_${_byjy_cfg}}")
        set(_byjy_actual   "${BYJY_LOCK_${_byjy_layer}_${_byjy_cfg}}")
        if(NOT "${_byjy_expected}" STREQUAL "${_byjy_actual}")
            message(FATAL_ERROR
                "引擎版本锁不一致，拒绝继续配置。\n"
                "  层：${_byjy_layer} / ${_byjy_cfg}\n"
                "  本作锁定：${_byjy_expected}\n"
                "  引擎当前：${_byjy_actual}\n"
                "  处理方式：确认引擎版本可升级后，同步修改 cmake/引擎版本锁.cmake；\n"
                "            或把 Engine/版本锁.cmake 恢复为本作锁定的版本。")
        endif()
    endforeach()
endforeach()

# =============================================================================
# 2. 接入 Engine 聚合层（EngineSystem + EngineFoundation）
# =============================================================================
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/接入下层.cmake")
include("${BYJY_PROJECT_ROOT}/Engine/EngineFoundation/cmake/版本工具.cmake")

set(BYJY_ENGINE_LIB_PATH "" CACHE STRING
    "Engine 聚合层静态库路径（分号列表，顺序同 EngineSystem;EngineFoundation）；留空则按版本锁解析")

if("${BYJY_ENGINE_LIB_PATH}" STREQUAL "")
    byjy_banben_jiexi_shuang(EngineSystem engine_system
        "${BYJY_PROJECT_ROOT}/Engine/EngineSystem"
        BYJY_ENGINE_SYSTEM_LIB BYJY_ENGINE_SYSTEM_SNAPSHOT BYJY_ENGINE_SYSTEM_VERSION)
    byjy_banben_jiexi_shuang(EngineFoundation engine_foundation
        "${BYJY_PROJECT_ROOT}/Engine/EngineFoundation"
        BYJY_ENGINE_FOUNDATION_LIB BYJY_ENGINE_FOUNDATION_SNAPSHOT BYJY_ENGINE_FOUNDATION_VERSION)
    if("${CMAKE_BUILD_TYPE}" STREQUAL "Release"
       OR "${CMAKE_BUILD_TYPE}" STREQUAL "RelWithDebInfo"
       OR "${CMAKE_BUILD_TYPE}" STREQUAL "MinSizeRel")
        set(BYJY_ENGINE_LIB_PATH "${BYJY_ENGINE_SYSTEM_LIB_Release};${BYJY_ENGINE_FOUNDATION_LIB_Release}")
    else()
        set(BYJY_ENGINE_LIB_PATH "${BYJY_ENGINE_SYSTEM_LIB_Debug};${BYJY_ENGINE_FOUNDATION_LIB_Debug}")
    endif()
else()
    list(LENGTH BYJY_ENGINE_LIB_PATH _byjy_override_count)
    if(_byjy_override_count GREATER 1)
        list(GET BYJY_ENGINE_LIB_PATH 0 _byjy_sys_lib)
        list(GET BYJY_ENGINE_LIB_PATH 1 _byjy_core_lib)
        set(BYJY_ENGINE_SYSTEM_LIB_Debug "${_byjy_sys_lib}")
        set(BYJY_ENGINE_SYSTEM_LIB_Release "${_byjy_sys_lib}")
        set(BYJY_ENGINE_FOUNDATION_LIB_Debug "${_byjy_core_lib}")
        set(BYJY_ENGINE_FOUNDATION_LIB_Release "${_byjy_core_lib}")
    endif()
endif()

# 分配置库路径与头快照根（与 OUT_LIB 同构的分号列表；锚点头按 $<CONFIG> 分别注入）
set(BYJY_ENGINE_LIB_PATH_DEBUG
    "${BYJY_ENGINE_SYSTEM_LIB_Debug};${BYJY_ENGINE_FOUNDATION_LIB_Debug}")
set(BYJY_ENGINE_LIB_PATH_RELEASE
    "${BYJY_ENGINE_SYSTEM_LIB_Release};${BYJY_ENGINE_FOUNDATION_LIB_Release}")
set(BYJY_ENGINE_LIB_PATH_INCLUDE_DEBUG
    "${BYJY_ENGINE_SYSTEM_SNAPSHOT_Debug};${BYJY_ENGINE_FOUNDATION_SNAPSHOT_Debug}")
set(BYJY_ENGINE_LIB_PATH_INCLUDE_RELEASE
    "${BYJY_ENGINE_SYSTEM_SNAPSHOT_Release};${BYJY_ENGINE_FOUNDATION_SNAPSHOT_Release}")

byjy_jieru_xiaceng(
    "${BYJY_PROJECT_ROOT}/Engine/cmake/对外接口.cmake"
    "BYJY_ENGINE"
    "BYJY_ENGINE_LIB_PATH"
)

foreach(_byjy_pair IN ITEMS "EngineSystem|BYJY_ENGINE_SYSTEM_LIB" "EngineFoundation|BYJY_ENGINE_FOUNDATION_LIB")
    string(REPLACE "|" ";" _byjy_parts "${_byjy_pair}")
    list(GET _byjy_parts 0 _byjy_target)
    list(GET _byjy_parts 1 _byjy_base)
    foreach(_byjy_cfg IN ITEMS DEBUG RELEASE)
        set(_byjy_cfg_lib "${${_byjy_base}_${_byjy_cfg}}")
        if(NOT "${_byjy_cfg_lib}" STREQUAL "" AND EXISTS "${_byjy_cfg_lib}")
            set_target_properties(${_byjy_target} PROPERTIES
                IMPORTED_LOCATION_${_byjy_cfg} "${_byjy_cfg_lib}")
        endif()
    endforeach()
    if(EXISTS "${${_byjy_base}_Release}")
        set_target_properties(${_byjy_target} PROPERTIES
            IMPORTED_LOCATION_RELWITHDEBINFO "${${_byjy_base}_Release}"
            IMPORTED_LOCATION_MINSIZEREL "${${_byjy_base}_Release}")
    endif()
endforeach()

foreach(_byjy_cfg IN ITEMS Debug Release)
    byjy_banben_hedui("Sliver-Era" EngineSystem "${_byjy_cfg}")
endforeach()

# =============================================================================
# 3. 接入渲染核心（EngineRenderer）
# =============================================================================
set(BYJY_RENDERER_LIB_PATH "" CACHE STRING
    "渲染层静态库路径（单库 EngineRenderer）；留空则按版本锁解析")

if("${BYJY_RENDERER_LIB_PATH}" STREQUAL "")
    byjy_banben_jiexi_shuang(EngineRenderer renderer
        "${BYJY_PROJECT_ROOT}/Engine/EngineRenderer"
        BYJY_RENDERER_LIB BYJY_RENDERER_SNAPSHOT BYJY_RENDERER_VERSION)
    if("${CMAKE_BUILD_TYPE}" STREQUAL "Release"
       OR "${CMAKE_BUILD_TYPE}" STREQUAL "RelWithDebInfo"
       OR "${CMAKE_BUILD_TYPE}" STREQUAL "MinSizeRel")
        set(BYJY_RENDERER_LIB_PATH "${BYJY_RENDERER_LIB_Release}")
    else()
        set(BYJY_RENDERER_LIB_PATH "${BYJY_RENDERER_LIB_Debug}")
    endif()
else()
    set(BYJY_RENDERER_LIB_Debug "${BYJY_RENDERER_LIB_PATH}")
    set(BYJY_RENDERER_LIB_Release "${BYJY_RENDERER_LIB_PATH}")
endif()

set(BYJY_RENDERER_LIB_PATH_DEBUG   "${BYJY_RENDERER_LIB_Debug}")
set(BYJY_RENDERER_LIB_PATH_RELEASE "${BYJY_RENDERER_LIB_Release}")
set(BYJY_RENDERER_LIB_PATH_INCLUDE_DEBUG   "${BYJY_RENDERER_SNAPSHOT_Debug}")
set(BYJY_RENDERER_LIB_PATH_INCLUDE_RELEASE "${BYJY_RENDERER_SNAPSHOT_Release}")

byjy_jieru_xiaceng(
    "${BYJY_PROJECT_ROOT}/Engine/EngineRenderer/cmake/对外接口.cmake"
    "BYJY_RENDERER"
    "BYJY_RENDERER_LIB_PATH"
)

foreach(_byjy_cfg IN ITEMS DEBUG RELEASE)
    set(_byjy_cfg_lib "${BYJY_RENDERER_LIB_${_byjy_cfg}}")
    if(NOT "${_byjy_cfg_lib}" STREQUAL "" AND EXISTS "${_byjy_cfg_lib}")
        set_target_properties(EngineRenderer PROPERTIES
            IMPORTED_LOCATION_${_byjy_cfg} "${_byjy_cfg_lib}")
    endif()
endforeach()
if(EXISTS "${BYJY_RENDERER_LIB_Release}")
    set_target_properties(EngineRenderer PROPERTIES
        IMPORTED_LOCATION_RELWITHDEBINFO "${BYJY_RENDERER_LIB_Release}"
        IMPORTED_LOCATION_MINSIZEREL "${BYJY_RENDERER_LIB_Release}")
endif()

foreach(_byjy_cfg IN ITEMS Debug Release)
    byjy_banben_hedui("Sliver-Era" EngineRenderer "${_byjy_cfg}")
endforeach()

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
        set(_byjy_snap "${${_byjy_base}_${_byjy_cfg}}")
        if(NOT IS_DIRECTORY "${_byjy_snap}")
            message(FATAL_ERROR
                "Sliver-Era：${_byjy_layer} 的 ${_byjy_cfg} 头快照目录不存在：${_byjy_snap}\n"
                "  请先构建引擎对应配置的版本缓存。")
        endif()
        byjy_jiaoyan_xiacengtou("Sliver-Era(${_byjy_cfg})" "${_byjy_snap}" "${_byjy_layer}"
            "${PROJECT_ROOT_DIR}/source")
    endforeach()
endforeach()

# 本作包含根：三层快照在前、项目根在后（工程内一律写 Engine/... 全路径）
set(BYJY_APP_INC
    "${BYJY_CORE_SNAPSHOT}"
    "${BYJY_SYSTEM_SNAPSHOT}"
    "${BYJY_RENDERER_SNAPSHOT}"
    "${BYJY_PROJECT_ROOT}"
)

# =============================================================================
# 5. 渲染层着色器部署
# =============================================================================
# 着色器与 EngineRenderer.lib 同版次：从其库路径上溯两级得到版本根，取其 shaders/。
foreach(_byjy_cfg IN ITEMS Debug Release)
    get_filename_component(_byjy_renderer_root "${BYJY_RENDERER_LIB_${_byjy_cfg}}/../.." ABSOLUTE)
    set(BYJY_RENDERER_SHADERS_${_byjy_cfg} "${_byjy_renderer_root}/shaders")
endforeach()
if(NOT IS_DIRECTORY "${BYJY_RENDERER_SHADERS_Debug}" AND NOT IS_DIRECTORY "${BYJY_RENDERER_SHADERS_Release}")
    message(FATAL_ERROR "未找到渲染层着色器目录：${BYJY_RENDERER_SHADERS_Debug}")
endif()
set(BYJY_RENDERER_SHADERS
    "$<IF:$<CONFIG:Debug>,${BYJY_RENDERER_SHADERS_Debug},${BYJY_RENDERER_SHADERS_Release}>")

# =============================================================================
# 6. 本作可执行文件
# =============================================================================
file(GLOB_RECURSE SLIVER_ERA_SOURCES CONFIGURE_DEPENDS
    "${PROJECT_ROOT_DIR}/source/*.cpp"
    "${PROJECT_ROOT_DIR}/source/*.c"
)
if(NOT SLIVER_ERA_SOURCES)
    message(FATAL_ERROR "source/ 下没有源文件")
endif()

add_executable(sliver_era ${SLIVER_ERA_SOURCES})
target_include_directories(sliver_era PRIVATE ${BYJY_APP_INC})
target_link_libraries(sliver_era PRIVATE EngineFoundation EngineSystem EngineRenderer)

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

# 着色器随可执行文件同目录部署
add_custom_command(TARGET sliver_era POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${BYJY_RENDERER_SHADERS}"
            "$<TARGET_FILE_DIR:sliver_era>/shaders"
    COMMENT "部署渲染层着色器 → $<TARGET_FILE_DIR:sliver_era>/shaders"
    VERBATIM
)
