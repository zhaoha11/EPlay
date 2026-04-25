#pragma once
#include<functional>
#include <unistd.h>
#include <sys/types.h>

class CSocketBase;
class Buffer;
class CFunctionBase
{
public:
    virtual ~CFunctionBase() {}//虚析构函数，保证子类对象被正确销毁
    virtual int operator()() { return -1; }
    virtual int operator()(CSocketBase*) { return -1; }
    virtual int operator()(CSocketBase*, const Buffer&) { return -1; }
};

template<typename _FUNCTION_, typename...ARGS>
class CFunction :public CFunctionBase
{
    std::function<int()>m_binder;// 统一的“可调用对象”包装
public:
    CFunction(_FUNCTION_&& func, ARGS&&... args) {
        m_binder = std::bind< int>(
            std::forward<_FUNCTION_>(func),
            std::forward<ARGS>(args)...
        );
    }
    ~CFunction() override = default;
    virtual int operator()() override {
        return m_binder(); // 调用已绑定的函数
    }
};//将普通函数，成员函数，lambda表达式等各种可调用对象统一封装成一个类，
//使得它们可以通过相同的接口被调用。这种设计模式在需要存储和调用不同类型的函数时非常有用，比如在回调机制、事件处理系统等场景中。
