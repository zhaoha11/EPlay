#pragma once
#include<unistd.h>
#include<sys/socket.h>
#include<sys/un.h>
#include<netinet/in.h>
#include<arpa/inet.h>
#include<string>
#include<fcntl.h>
#include"Public.h"
enum SockAttr {
	SOCK_ISSERVER = 1, //二进制0001
	SOCK_ISNONBLOCK = 2,
	SOCK_ISUDP = 4,
	SOCK_ISIP = 8,//是否为IP协议，1表示IP协议，0表示本地套接字
	SOCK_ISREUSE = 16 //是否重用地址
};
class CSockParam {
public:
	CSockParam() {
		bzero(&addr_in, sizeof(addr_in));
		bzero(&addr_un, sizeof(addr_un));
		port = -1;
		attr = 0;//默认客户端，阻塞，tcp
	}
	CSockParam(const Buffer&ip ,short port,int attr) {
		this->ip = ip;
		this->port = port;
		this->attr = attr;
		addr_in.sin_family = AF_INET;
		addr_in.sin_port = htons(port);
		addr_in.sin_addr.s_addr = inet_addr(ip);
	}
	CSockParam(const sockaddr_in* addrin, int attr) {
		this->ip = ip;
		this->port = port;
		this->attr = attr;
		memcpy(&addr_in, addrin, sizeof(addr_in));
	}
	CSockParam(const Buffer& path,int attr) {
		ip = path;
		addr_un.sun_family = AF_UNIX;
		strcpy(addr_un.sun_path, path);
		this->attr = attr;

	}
	~CSockParam() {}
	CSockParam(const CSockParam& param) {
		ip = param.ip;
		port = param.port;
		attr = param.attr;
		memcpy(&addr_in, &param.addr_in, sizeof(addr_in));
		memcpy(&addr_un, &param.addr_un, sizeof(addr_un));
	}
public:
	CSockParam& operator=(const CSockParam& param) { 
		if (this != &param) {
			ip = param.ip;
			port = param.port;
			attr = param.attr;
			memcpy(&addr_in, &param.addr_in, sizeof(addr_in));
			memcpy(&addr_un, &param.addr_un, sizeof(addr_un));
		}
		return *this; 
	}
	sockaddr* addrin() { return(sockaddr*)&addr_in; }
	sockaddr* addrun() { return(sockaddr*)&addr_un; }
public:
	//地址
	sockaddr_in addr_in;
	sockaddr_un addr_un;
	//ip
	Buffer ip;
	//端口
	short port;
	//参考SockAttr
	int attr;

};
class CSocketBase
{
public:
	CSocketBase() {
		m_socket = -1;
		m_status = 0;
	}
	virtual ~CSocketBase() {
		Close();
	}//传递析构操作
public:
	virtual int Init(const CSockParam& param) = 0;//初始化
	virtual int Link(CSocketBase** pClient=NULL) = 0;//连接
	virtual int Send(const Buffer& data) = 0;//发送数据
	virtual int Recv(Buffer& data) = 0;//接收数据
	virtual int Close() {//关闭连接
		m_status = 3;
		if (m_socket != -1) {
			if((m_param.attr& SOCK_ISSERVER) &&//服务器
				((m_param.attr& SOCK_ISIP)==0))//非IP
			unlink(m_param.ip);//删除socket文件
			int fd = m_socket;
			m_socket = -1;
			close(fd);

		}
		return 0;
	}
	virtual operator int() { return m_socket; }
	virtual operator int()const { return m_socket; }
	virtual operator  const sockaddr_in* () const { return &m_param.addr_in; }
	virtual operator  sockaddr_in* ()  { return &m_param.addr_in; }
protected:
	int m_socket;
	int m_status;//连接状态 0未初始化 1初始化 2连接完成 3已经关闭
	CSockParam m_param;//初始化参数

};
class CSocket :public CSocketBase {
public:
	CSocket() : CSocketBase() {}
	CSocket(int sock): CSocketBase() {
		m_socket = sock;
		
	}
	
	virtual ~CSocket() {
		Close();
	}//传递析构操作
public:
	//初始化
	virtual int Init(const CSockParam& param) {
		if ( m_status != 0)return -1;
		m_param = param;
		int type = (m_param.attr & SOCK_ISUDP) ?  SOCK_DGRAM:SOCK_STREAM ;
		if (m_socket == -1) {
			if (param.attr & SOCK_ISIP)
				m_socket = socket(PF_INET, type, 0);
			else
			    m_socket = socket(PF_LOCAL, type, 0);
		}	
		else
			m_status = 2;//accept来的套接字，已经处于连接状态
		if (m_socket == -1)return -2;
		
		int ret = 0;
		if (m_param.attr & SOCK_ISREUSE) {
			int option = 1;
			//让套接字可以“地址复用”，解决端口被占用问题！
			ret = setsockopt(m_socket, SOL_SOCKET, SO_REUSEADDR, &option, sizeof(option));
			if (ret == -1)return -7;
		}
		if(m_param.attr & SOCK_ISSERVER) {
			if (m_param.attr & SOCK_ISIP) {
				ret = bind(m_socket, m_param.addrin(), sizeof(m_param.addr_in));
			}
			else {
				unlink(m_param.ip);//服务器删除之前套接字文件，防止bind失败
				ret = bind(m_socket, m_param.addrun(), sizeof(m_param.addr_un));
			}
			if (ret == -1)return -3;
			ret = listen(m_socket, 32);
			if (ret == -1)return-4;
		}
		//如果是 阻塞的，设置为非阻塞
		if (m_param.attr & SOCK_ISNONBLOCK) {
			int option = fcntl(m_socket, F_GETFL);
			if (option == -1)return -5;
			option |= O_NONBLOCK;
			ret = fcntl(m_socket, F_SETFL, option);
			if (ret == -1)return -6;
		}
		if (m_status == 0) {
			m_status = 1;
		}
		return 0;
	}
	
	virtual int Link(CSocketBase** pClient = NULL) {
		if (m_status <= 0 || (m_socket == -1))return -1;
		int ret = 0;
		if (m_param.attr & SOCK_ISSERVER) {
			if (pClient == NULL)return -2;
			CSockParam param;
			int fd = -1;
			socklen_t len = 0;
			if (m_param.attr & SOCK_ISIP) {
				param.attr |= SOCK_ISIP;
				len = sizeof(sockaddr_in);
				fd = accept(m_socket, param.addrin(), &len);
			}
			else {
				len = sizeof(sockaddr_un);
				fd = accept(m_socket, param.addrun(), &len);
				
			}
			if (fd == -1)return -3;
			*pClient = new CSocket(fd);
			if (*pClient == NULL)return-4;
			ret = (*pClient)->Init(param);//初始化客户端连接
			if (ret != 0) {
				delete* pClient;
				*pClient = NULL;
				return -5;
			}
		}
		else
		{
			if (m_param.attr & SOCK_ISIP) {
				ret = connect(m_socket, m_param.addrin(), sizeof(m_param.addr_in));
			}
			else{
				ret = connect(m_socket, m_param.addrun(), sizeof(m_param.addr_un));
			}
			
			if (ret != 0) {
				printf("connect failed errno:%d %s\n", errno, strerror(errno));
				return -6;
			}
		}
		m_status = 2;
		return 0;
	}
	virtual int Send(const Buffer& data) {
		//printf("%s(%d):[%s]m_status=%d m_socket=%d\n", __FILE__, __LINE__, __FUNCTION__, m_status, (int)m_socket);
		if (m_status < 2 || (m_socket == -1))return -1;
		ssize_t index = 0;
		while (index<(ssize_t)data.size()) {
			ssize_t len = write(m_socket, (char*)data + index, data.size() - index);
			if (len == 0)return -2;
			if (len < 0)return -3;
			index += len;
		}
		return 0;
	}
	virtual int Recv(Buffer& data) {
		if (m_socket == -1 || (m_status < 2))return -1;
		data.resize(1024 * 1024);
		size_t len = read(m_socket, (char*)data, data.size());
		if (len > 0) {
			data.resize(len);
			return (int)len;
		}
		data.clear();
		if (len < 0) {
			if (errno == EINTR || (errno == EAGAIN)) {
				data.clear();
				return 0;//没有收到数据
			}
			return -2;
		}
		return -3;
	}
	virtual int Close() {//关闭连接
		return CSocketBase::Close();
	}

};