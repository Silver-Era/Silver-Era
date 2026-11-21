# =============================================================================
# 《Sliver-Era》构建脚本
# =============================================================================
# 位置：白银纪元/Application/Game/Sliver-Era
#
# 分层契约（与 Engine/Application 其余层一致）：
#   EngineFoundation → EngineSystem → EngineRenderer → 本作
#   本作只链接「已经构建好的」引擎静态库，不拉入任何下层源码。
#
# 外部库布局（与 src/ 平级，统一放在 external/）：
#   external/Json、external/bullet3、external/Lua、external/Sol2、
#   external/SDL3、external/VulkanMemoryAllocator、external/vulkan
#   第三方头与导入库均为项目内副本，构建脚本只写相对路径。
#   Engine 三层属于第一方层（两份配置合计约 1 GB），不重复拷贝进 external，
#   而是按 Engine/版本缓存 的锁定版本接入；external/ 只收第三方库。
#
# 版本锁定（本作自有，不随 Engine/版本锁.cmake 漂移）：
#   cmake/引擎版本锁.cmake 固定六条版本哈希（三层 × Debug/Release），
#   构建期直接解析到 Engine/版本缓存/<层>/x64-<配置>/<哈希>/ 的冻结副本。
#   引擎下层继续迭代时，本作仍停留在已验证的自洽版本，不会被带入不兼容改动；
#   升级必须显式修改本文件中的哈希并重新完成双配置验证。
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
# 1. 引擎版本解析 —— 严格锁定到本作声明的六条哈希
# =============================================================================
include("${PROJECT_ROOT_DIR}/cmake/引擎版本锁.cmake")
set(BYJY_ENGINE_CACHE_ROOT "${BYJY_PROJECT_ROOT}/Engine/版本缓存")

foreach(_byjy_layer IN ITEMS EngineFoundation EngineSystem EngineRenderer)
    if("${_byjy_layer}" STREQUAL "EngineFoundation")
        set(_byjy_prefix "BYJY_ENGINE_FOUNDATION")
    elseif("${_byjy_layer}" STREQUAL "EngineSystem")
        set(_byjy_prefix "BYJY_ENGINE_SYSTEM")
    else()
        set(_byjy_prefix "BYJY_RENDERER")
    endif()

    foreach(_byjy_cfg IN ITEMS Debug Release)
        set(_byjy_version "${SLIVER_ERA_LOCK_${_byjy_layer}_${_byjy_cfg}}")
        if("${_byjy_version}" STREQUAL "")
            message(FATAL_ERROR "本作未锁定 ${_byjy_layer} / ${_byjy_cfg} 的版本（cmake/引擎版本锁.cmake）")
        endif()

        set(_byjy_root "${BYJY_ENGINE_CACHE_ROOT}/${_byjy_layer}/x64-${_byjy_cfg}/${_byjy_version}")
        set(_byjy_lib  "${_byjy_root}/lib/${_byjy_layer}.lib")
        set(_byjy_inc  "${_byjy_root}/include")
        if(NOT EXISTS "${_byjy_lib}" OR NOT IS_DIRECTORY "${_byjy_inc}")
            message(FATAL_ERROR
                "找不到 ${_byjy_layer} / ${_byjy_cfg} 的锁定版本 ${_byjy_version}\n"
                "  期望目录：${_byjy_root}\n"
                "  处理方式：① 先构建引擎该层该配置以产出版本缓存；\n"
                "            ② 或把 cmake/引擎版本锁.cmake 改为缓存中确实存在的版本。")
        endif()

        set(${_byjy_prefix}_LIB_${_byjy_cfg} "${_byjy_lib}")
        set(${_byjy_prefix}_SNAPSHOT_${_byjy_cfg} "${_byjy_inc}")
        # 供版本工具做全链一致性校验与依赖版本记录
        set(BYJY_RESOLVED_VERSION_${_byjy_layer}_${_byjy_cfg} "${_byjy_version}")
        set(BYJY_RESOLVED_ROOT_${_byjy_layer}_${_byjy_cfg} "${_byjy_root}")
    endforeach()
endforeach()

# 与 Engine/版本锁.cmake 的差异仅作提示：本作不跟随共享锁漂移
if(EXISTS "${BYJY_PROJECT_ROOT}/Engine/版本锁.cmake")
    include("${BYJY_PROJECT_ROOT}/Engine/版本锁.cmake")
    foreach(_byjy_layer IN ITEMS EngineFoundation EngineSystem EngineRenderer)
        foreach(_byjy_cfg IN ITEMS Debug Release)
            if(NOT "${BYJY_LOCK_${_byjy_layer}_${_byjy_cfg}}" STREQUAL "${SLIVER_ERA_LOCK_${_byjy_layer}_${_byjy_cfg}}")
                message(STATUS
                    "版本锁提示：${_byjy_layer} / ${_byjy_cfg} 引擎当前为 ${BYJY_LOCK_${_byjy_layer}_${_byjy_cfg}}，"
                    "本作仍锁定 ${SLIVER_ERA_LOCK_${_byjy_layer}_${_byjy_cfg}}")
            endif()
        endforeach()
    endforeach()
endif()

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
            "${PROJECT_ROOT_DIR}/src")
    endforeach()
endforeach()

# 本作包含根：三层快照在前、项目根在后（工程内一律写 Engine/... 全路径）
set(BYJY_APP_INC
    "${BYJY_CORE_SNAPSHOT}"
    "${BYJY_SYSTEM_SNAPSHOT}"
    "${BYJY_RENDERER_SNAPSHOT}"
    "${BYJY_PROJECT_ROOT}"
)

# 第三方库包含根与导入库（项目内副本，与 src/ 平级的 external/）
set(SLIVER_ERA_EXTERNAL_ROOT "${PROJECT_ROOT_DIR}/external")
set(SLIVER_ERA_EXTERNAL_INC
    "${SLIVER_ERA_EXTERNAL_ROOT}/Json"
    "${SLIVER_ERA_EXTERNAL_ROOT}/bullet3/src"
    "${SLIVER_ERA_EXTERNAL_ROOT}/Lua"
    "${SLIVER_ERA_EXTERNAL_ROOT}/Sol2/include"
    "${SLIVER_ERA_EXTERNAL_ROOT}/SDL3/include"
    "${SLIVER_ERA_EXTERNAL_ROOT}/SDL3/include/build_config"
    "${SLIVER_ERA_EXTERNAL_ROOT}/VulkanMemoryAllocator/include"
    "${SLIVER_ERA_EXTERNAL_ROOT}/vulkan"
)
set(SLIVER_ERA_EXTERNAL_LINK
    "${SLIVER_ERA_EXTERNAL_ROOT}/vulkan/vulkan-1.lib"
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
    "${PROJECT_ROOT_DIR}/src/*.cpp"
    "${PROJECT_ROOT_DIR}/src/*.c"
)
if(NOT SLIVER_ERA_SOURCES)
    message(FATAL_ERROR "src/ 下没有源文件")
endif()

add_executable(sliver_era ${SLIVER_ERA_SOURCES})
target_include_directories(sliver_era PRIVATE ${BYJY_APP_INC} ${SLIVER_ERA_EXTERNAL_INC})
target_link_libraries(sliver_era PRIVATE
    EngineFoundation EngineSystem EngineRenderer
    ${SLIVER_ERA_EXTERNAL_LINK}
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

# 着色器随可执行文件同目录部署
add_custom_command(TARGET sliver_era POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${BYJY_RENDERER_SHADERS}"
            "$<TARGET_FILE_DIR:sliver_era>/shaders"
    COMMENT "部署渲染层着色器 → $<TARGET_FILE_DIR:sliver_era>/shaders"
    VERBATIM
)
