#pragma once
#include "Socket.h"
#include "Epoll.h"
#include "ThreadPool.h"
#include "Process.h"
template<typename _FUNCTION_, typename... _ARGS_>
class CConnectedFunction : public CFunctionBase
{
	// 使用 std::function 包装，参数类型固定为 (CSocketBase*)
	std::function<int(CSocketBase*)> m_binder;

public:
	// 构造时，把可调用对象和参数绑定，生成一个无参的“工厂”
	// 但存储到 m_binder 时，会适配成 int(CSocketBase*) 类型
	CConnectedFunction(_FUNCTION_ func, _ARGS_... args)
		: m_binder(std::bind(func, args...)) // 这里可以捕获外部参数
	{
	}

	int operator()(CSocketBase* pClient) override {
		return m_binder(pClient);
	}
};

// 3. 接收数据回调类 (参数: CSocketBase*, const Buffer&)
template<typename _FUNCTION_, typename... _ARGS_>
class CReceivedFunction : public CFunctionBase
{
	std::function<int(CSocketBase*, const Buffer&)> m_binder;

public:
	CReceivedFunction(_FUNCTION_ func, _ARGS_... args)
		: m_binder(std::bind(func, args...))
	{
	}
	int operator()(CSocketBase* pClient, const Buffer& data) override {
		return m_binder(pClient, data);
	}
};
// 4. 业务类，提供接口设置回调函数
class CBusiness {
public:
	CBusiness()
		:m_connectedcallback(NULL), m_recvcallback(NULL)
	{}
	virtual int BusinessProcess(CProcess* proc) = 0;//TODO:处理server发过来的fd,循环接收
	template<typename _FUNCTION_, typename... _ARGS_>
	int setConnectedCallback(_FUNCTION_ func, _ARGS_... args) {
		m_connectedcallback = new CConnectedFunction< _FUNCTION_, _ARGS_...>(func, args...);//将业务函数打包成对象
		if (m_connectedcallback == NULL)return -1;
		return 0;
	}
	template<typename _FUNCTION_, typename... _ARGS_>
	int setRecvCallback(_FUNCTION_ func, _ARGS_... args) {
		m_recvcallback = new CReceivedFunction< _FUNCTION_, _ARGS_...>(func, args...);
		if (m_recvcallback == NULL)return -1;
		return 0;
	}
protected:
	CFunctionBase* m_connectedcallback;
	CFunctionBase* m_recvcallback;
	
};
class CServer
{
public:
	CServer();
	~CServer(){ Close(); }
	CServer(const CServer&) = delete;
	CServer& operator=(const CServer&) = delete;
public:
	int Init(CBusiness* business, const Buffer& ip = "0.0.0.0", short port = 9999);
	int Run();
	int Close();
private:
	int ThreadFunc();
private:
	CThreadPool m_pool;
	CSocketBase* m_server;
	CEpoll m_epoll;
	CProcess m_process;
	CBusiness* m_business;//业务模块 需要我们手动delete
};

