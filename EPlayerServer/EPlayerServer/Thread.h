#pragma once
#include<unistd.h>
#include<fcntl.h>
#include<pthread.h>
#include"Function.h"
#include<iostream>
#include<signal.h>
#include<map>
class CThread {
public:
	CThread() {
		m_func = NULL;
		m_threadId = 0;//~0是无符号整数的最大值，表示线程ID未初始化或无效。
		m_bpaused = false;
	}
	template<class F, class... Args>
	CThread(F&& f, Args&&... args)
		:m_func(new CFunction <F, Args...>(std::forward<F>(f), std::forward<Args>(args)...))
	{
		m_threadId = 0;
		m_bpaused = false;
	}
	~CThread(){}
public:
	CThread(const CThread& other) = delete;
	CThread operator=(const CThread& other) = delete;
public:
	template<class F, class... Args>
	int SetThreadFunc(F&& f, Args&&... args) {
		m_func = new CFunction <F, Args...>(std::forward<F>(f), std::forward<Args>(args)...);
		return 0;
	}
	int Start() {
		pthread_attr_t attr;
		int ret = 0;
		ret = pthread_attr_init(&attr);
		if (ret != 0) return -1;
		//设置分离状态，系统自动回收资源，无需其他线程pthread_join（）
		ret = pthread_attr_setdetachstate(&attr, PTHREAD_CREATE_JOINABLE);
		if (ret != 0) return -2;
		ret = pthread_create(&m_threadId, &attr, &CThread::ThreadEntry, this);
		if (ret != 0) return -4;
		m_mapThread[m_threadId] = this;
		ret = pthread_attr_destroy(&attr);
		if (ret != 0) return -5;
		return 0;
	}
	int Pause() {
		if (m_threadId == 0)return-1;
		if (m_bpaused) {
			m_bpaused = false;
			return 0;     
		}
		m_bpaused = true; //标记为暂停状态
		int ret = pthread_kill(m_threadId, SIGUSR1);
		if (ret == 0)
		{
			m_bpaused = false;
			return-2;
		}
	   
		return 0;
	}
	int Stop() {
		if (m_threadId != 0) {
			pthread_t thread = m_threadId;
			m_threadId = 0;
			timespec ts;
			ts.tv_sec = 0;
			ts.tv_nsec = 100 * 1000000;
			int ret=pthread_timedjoin_np(thread, NULL, &ts);
			if (ret == ETIMEDOUT) {
				//pthread_detach(thread);
				pthread_kill(thread, SIGUSR2);
			}
		}
		return 0;
	}
	bool isValid() const { return m_threadId != 0; }
private:
	static void* ThreadEntry(void* arg) {
		CThread* thiz = (CThread*)arg;
		
		struct sigaction act={0};
		act.sa_flags = SA_SIGINFO;//我要使用【带详细信息】的信号处理函数
		act.sa_sigaction = &CThread::Sigaction; // 设置信号处理函数
		sigaction(SIGUSR1, &act, NULL);
		sigaction(SIGUSR2, &act, NULL);
		thiz->ThreadFunc();
		if (thiz->m_threadId)thiz->m_threadId = 0;
		pthread_t thread = pthread_self(); // 不是冗余，有可能被stop函数把m_thread给清零了
		auto it = m_mapThread.find(thread);
		if (it != m_mapThread.end())
			m_mapThread[thread] = NULL;
		pthread_detach(pthread_self());
		
		pthread_exit(NULL);   //退出线程
	}
	static void Sigaction(int signo,siginfo_t* info,void* context) {
		pthread_t tid = pthread_self();
		auto it = m_mapThread.find(tid);
		if (it == m_mapThread.end()) return;
		CThread* thiz = it->second;
		if (!thiz) return;
		if (signo == SIGUSR1) {
			// 线程暂停：这里死循环，直到 m_bpaused = false
			while (thiz->m_bpaused) {
				if (thiz->m_threadId == 0) {
					pthread_exit(NULL);
				}
				usleep(1000); // 等待恢复
			}
		}
		else if (signo == SIGUSR2) {
			pthread_exit(NULL);
		}
	}
	void ThreadFunc() {
		if (m_func != NULL) {
			int ret = (*m_func)();
			if (ret != 0) {
				printf("%s(%d):[%s]ret=%d\n",__FILE__,__LINE__,__FUNCTION__,ret); 
			}
		}
	}
private:
	CFunctionBase* m_func;// 线程要跑的任务
	pthread_t m_threadId;// 线程ID
	bool m_bpaused;//true暂停，false 运行中
	static std::map<pthread_t, CThread*>m_mapThread;//全局线程列表，保存线程ID和线程对象的映射关系，方便信号处理函数根据线程ID找到对应的线程对象
};