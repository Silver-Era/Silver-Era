// 引擎日志系统（全局实例 engine::logger）
#include "Engine/EngineFoundation/src/log/日志系统运行包.h"
// 渲染核心公共头（零 Vulkan / SDL 类型）
#include "Engine/EngineRenderer/src/render/Renderer/渲染器.h"

/*
主程序
当前阶段仅验证三件事：
<1>引擎三层头快照可被本作按 Engine/... 全路径引用；
<2>EngineFoundation / EngineSystem / EngineRenderer 静态库可正确链接；
<3>版次锚点与版本锁一致（不一致会在链接期报 LNK2019）。
*/
int main()
{
    // 设置日志根目录（空串表示整个项目）
    engine::logger.root_set("");
    // 输出启动信息，验证引擎基础库链接
    engine::logger.info("Sliver-Era：引擎基座就绪");
    // 返回正常退出码
    return 0;
}
