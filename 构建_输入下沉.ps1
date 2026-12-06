$ErrorActionPreference = 'Stop'

# 纯 ASCII 临时目录，规避 MSVC 调试记录对中文路径的失败
$env:TMP = 'C:\Temp'
$env:TEMP = 'C:\Temp'
if (!(Test-Path 'C:\Temp')) { New-Item -ItemType Directory -Path 'C:\Temp' | Out-Null }

# 进入 VS 开发人员环境
. 'D:\ViusalStudioCommunity2026\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation

# VS 环境会重置代码页，必须在之后切 UTF-8（头依赖记录）
chcp 65001 | Out-Null

$cmake = 'D:\ViusalStudioCommunity2026\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe'

# 1) 构建系统层 Debug
& $cmake --build 'd:\代码仓库\SilverEngine\Engine\EngineSystem\out\build\x64-Debug'
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

# 2) 重新配置并构建系统层测试
& $cmake -S 'd:\代码仓库\SilverEngine\Engine\EngineSystem\tests' -B 'd:\代码仓库\SilverEngine\Engine\EngineSystem\tests\out\build\x64-Debug' -G Ninja -DCMAKE_BUILD_TYPE=Debug
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $cmake --build 'd:\代码仓库\SilverEngine\Engine\EngineSystem\tests\out\build\x64-Debug'
exit $LASTEXITCODE
