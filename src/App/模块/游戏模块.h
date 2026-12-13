#pragma once

namespace Sliver_Era
{
    /*
    游戏模块接口
    生命周期由游戏应用统一调度：初始化正序、更新正序、关闭逆序。
    模块不自行创建窗口、线程或渲染器。
    */
    class 游戏模块
    {
    public:
        virtual ~游戏模块(void) = default;

        // 模块名称（日志与自检用）
        virtual const char* 名称(void) const = 0;
        // 初始化（返回 false 视为整体初始化失败）
        virtual bool init(void) = 0;
        // 固定步长更新
        virtual void update(float dt) = 0;
        // 关闭（幂等）
        virtual void shutdown(void) = 0;
    };
}
