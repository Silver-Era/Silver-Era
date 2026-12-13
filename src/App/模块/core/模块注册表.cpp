#include "App/模块/模块注册表.h"

#include <cstring>

namespace Sliver_Era
{
    bool 模块注册表::注册(游戏模块* module)
    {
        //空指针拒绝
        if (module == nullptr)
            return false;
        //容量已满拒绝
        if (count >= 容量)
            return false;

        //重名拒绝
        for (std::size_t index = 0; index < count; ++index)
        {
            if (std::strcmp(modules[index]->名称(), module->名称()) == 0)
                return false;
        }

        modules[count] = module;
        ++count;
        return true;
    }

    bool 模块注册表::init(void)
    {
        //正序初始化
        for (std::size_t index = 0; index < count; ++index)
        {
            if (!modules[index]->init())
            {
                //失败时逆序关闭已初始化模块
                for (std::size_t done = index; done > 0; --done)
                    modules[done - 1]->shutdown();
                initialized = 0;
                return false;
            }
            ++initialized;
        }
        return true;
    }

    void 模块注册表::update(float dt)
    {
        //仅更新已初始化模块（正序）
        for (std::size_t index = 0; index < initialized; ++index)
            modules[index]->update(dt);
    }

    void 模块注册表::shutdown(void)
    {
        //逆序关闭
        for (std::size_t index = initialized; index > 0; --index)
            modules[index - 1]->shutdown();

        //清空注册表
        modules.fill(nullptr);
        count = 0;
        initialized = 0;
    }

    std::size_t 模块注册表::数量(void) const
    {
        return count;
    }

    const char* 模块注册表::名称(std::size_t index) const
    {
        //越界返回空串
        if (index >= count)
            return "";
        return modules[index]->名称();
    }
}
