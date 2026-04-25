#pragma once
#include "Logger.h"
#include "CServer.h"
#include <map>

#include"CHttpParser.h"
#include "MysqlClient.h"
#include"Crypto.h"

#include"jsoncpp/json.h"




DECLARE_TABLE_CLASS(edoyunLogin_user_mysql, _mysql_table_)
DECLARE_MYSQL_FIELD(TYPE_INT, user_id, NOT_NULL | PRIMARY_KEY | AUTOINCREMENT, "INTEGER", "", "", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_qq, NOT_NULL | DEFAULT, "VARCHAR", "(15)", "", "")  //QQ号
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_phone, NOT_NULL | DEFAULT, "VARCHAR", "(11)", "18888888888", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_name, NOT_NULL | DEFAULT, "VARCHAR", "(50)", "", "")    //姓名
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_nick, NOT_NULL | DEFAULT, "VARCHAR", "(50)", "", "")    //昵称
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_wechat, DEFAULT, "VARCHAR", "(50)", "", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_wechat_id, DEFAULT, "VARCHAR", "(50)", "", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_address, DEFAULT, "VARCHAR", "(255)", "", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_province, DEFAULT, "VARCHAR", "(50)", "", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_country, DEFAULT, "VARCHAR", "(50)", "", "")
DECLARE_MYSQL_FIELD(TYPE_INT, user_age, DEFAULT | CHECK, "INTEGER", "", "18", "")
DECLARE_MYSQL_FIELD(TYPE_INT, user_male, DEFAULT, "BOOL", "", "1", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_flags, DEFAULT, "VARCHAR", "(50)", "0", "")
DECLARE_MYSQL_FIELD(TYPE_REAL, user_experience, DEFAULT, "REAL", "", "0.0", "")
DECLARE_MYSQL_FIELD(TYPE_INT, user_level, DEFAULT | CHECK, "INTEGER", "", "0", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_class_priority, DEFAULT, "VARCHAR", "(50)", "", "")
DECLARE_MYSQL_FIELD(TYPE_REAL, user_time_per_viewer, DEFAULT, "REAL", "", "0.0", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_career, DEFAULT, "VARCHAR", "(50)", "", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_password, NOT_NULL | DEFAULT, "VARCHAR", "(255)", "", "")
DECLARE_MYSQL_FIELD(TYPE_INT, user_birthday, DEFAULT, "INT", "", "0", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_describe, DEFAULT, "VARCHAR", "(255)", "", "")
DECLARE_MYSQL_FIELD(TYPE_VARCHAR, user_education, DEFAULT, "VARCHAR", "(50)", "", "")
DECLARE_MYSQL_FIELD(TYPE_INT, user_register_time, NOT_NULL | DEFAULT, "INT", "", "0", "")
DECLARE_TABLE_CLASS_EDN()
/*
* 1. 客户端的地址问题
* 2. 连接回调的参数问题
* 3. 接收回调的参数问题
*/
#define ERR_RETURN(ret, err) if(ret!=0){TRACEE("ret= %d errno = %d msg = [%s]", ret, errno, strerror(errno));return err;}

#define WARN_CONTINUE(ret) if(ret!=0){TRACEW("ret= %d errno = %d msg = [%s]", ret, errno, strerror(errno));continue;}

class CEdoyunPlayerServer :
	public CBusiness
{
public:
	CEdoyunPlayerServer(unsigned count) :CBusiness() {
		m_count = count;
	}
	~CEdoyunPlayerServer() {
		if (m_db) {
			CDatabaseClient* db = m_db;
			m_db = NULL;
			db->Close();
			delete db;
		}
		m_epoll.Close();
		m_pool.Close();
		for (auto it : m_mapClients) {
			if (it.second) {
				delete it.second;
			}
		}
		m_mapClients.clear();
	}
	virtual int BusinessProcess(CProcess* proc) {
		using namespace std::placeholders;
		int ret = 0;
		m_db = new CMysqlClient();
		if (m_db == NULL) {
			TRACEE("no more memory!");
			return -1;
		}
		KeyValue args;
		args["host"] = "127.0.0.1";
		args["user"] = "root";
		args["password"] = "123456";
		args["port"] = 3306;
		args["db"] = "edoyun";
		//连接数据库
		ret = m_db->connect(args);
		ERR_RETURN(ret, -2);
		//生成建表语句执行
		edoyunLogin_user_mysql user;
		ret = m_db->Exec(user.Create());
		ERR_RETURN(ret, -3);
		//设置回调函数，将要执行的函数指针转化成对象，到需要的时候调用对象即可
		ret = setConnectedCallback(&CEdoyunPlayerServer::Connected, this, _1);
		ERR_RETURN(ret, -4);
		ret = setRecvCallback(&CEdoyunPlayerServer::Received, this, _1, _2);
		ERR_RETURN(ret, -5);
		ret = m_epoll.Create(m_count);
		ERR_RETURN(ret, -6);
		ret = m_pool.Start(m_count);
		ERR_RETURN(ret, -7);
		for (unsigned i = 0; i < m_count; i++) {
			ret = m_pool.AddTask(&CEdoyunPlayerServer::ThreadFunc, this);//向线程池中添加处理函数
			ERR_RETURN(ret, -8);
		}
		int sock = 0;
		sockaddr_in addrin;
		//业务子进程在 BusinessProcess() 里循环 RecvSocket(sock, &addrin) 收这个 fd，再把它注册到自己的 epoll，
		while (m_epoll != -1) {
			//接收到网络服务器发送过来的客户端fd
			ret = proc->RecvSocket(sock,&addrin);
			if (ret < 0 || (sock == 0))break;
			CSocketBase* pClient = new CSocket(sock);//创建 CSocket 对象。
			if (pClient == NULL)continue;
			ret=pClient->Init(CSockParam(&addrin, SOCK_ISIP | SOCK_ISNONBLOCK));//设置为非阻塞，边缘触发
			WARN_CONTINUE(ret);
			ret = m_epoll.Add(sock, EpollData((void*)pClient));
			if (m_connectedcallback) {
				(*m_connectedcallback)(pClient);
			}
			WARN_CONTINUE(ret);
		}
		return 0;
	}
private:
	int Connected(CSocketBase* pClient) {
		//TODO:客户端连接处理 简单打印一下客户端信息
		sockaddr_in* paddr = *pClient;
		TRACEI("client connected addr %s port:%d", inet_ntoa(paddr->sin_addr), paddr->sin_port);
		return 0;
	}
	int Received(CSocketBase* pClient, const Buffer& data) {
		TRACEI("接收到数据！");
		//TODO:主要业务，在此处理
		//HTTP 解析
		int ret = 0;
		Buffer response = "";
		ret = HttpParser(data);
		//验证结果的反馈
		if (ret != 0) {//验证失败
			TRACEE("http parser failed!%d", ret);

		}
		response = MakeResponse(ret);
		ret = pClient->Send(response);
		if (ret != 0) {
			TRACEE("http response failed!%d [%s]", ret,response);
		}
		else {
			TRACEI("http response success!%d", ret);
		}
		return 0;
	}
	int HttpParser(const Buffer& data) {
		CHttpParser parser;
		size_t size = parser.Parser(data);
		if (size == 0 || (parser.Errno() != 0)) {
			TRACEE("size %llu errno:%u", size, parser.Errno());
			return -1;
		}
		if (parser.Method() == HTTP_GET) {
			//get 处理
			UrlParser url("https://192.168.3.128:9999" + parser.Url());
			int ret = url.Parser();
			if (ret != 0) {
				TRACEE("ret = %d url[%s]", ret, "https://192.168.3.128:9999" + parser.Url());
				return -2;
			}
			Buffer uri = url.Uri();
			TRACEI("****** uri=%s,m_port=%d", (char*)uri,url.Port());
			if (uri == "login") {
				//处理登录
				Buffer time = url["time"];
				Buffer salt = url["salt"]; //随机数
				Buffer user = url["user"];
				Buffer sign = url["sign"];
				TRACEI("time %s salt %s user %s sign %s", (char*)time, (char*)salt, (char*)user, (char*)sign);
				//数据库的查询
			   edoyunLogin_user_mysql dbuser;
			   Result result;
			   Buffer sql = dbuser.Query("user_name=\"" + user + "\"");
			   ret = m_db->Exec(sql, result, dbuser);
			   if (ret != 0) {
				   TRACEE("sql=%s ret=%d", (char*)sql, ret);
				   return -3;
			   }
			   if (result.size() == 0) {
				   TRACEE("no result sql=%s ret=%d", (char*)sql, ret);
				   return -4;
			   }
			   if (result.size() != 1) {
				   TRACEE("more than one sql=%s ret=%d", (char*)sql, ret);
				   return -5;
			   }
			   auto user1 = result.front();
			   //根据用户找密码验证
			   Buffer pwd = *user1->Fields["user_password"]->Value.String;
			   TRACEI("password = %s", (char*)pwd);
				//登录请求的验证
			   const char* MD5_KEY = "*&^%$#@b.v+h-b*g/h@n!h#n$d^ssx,.kl<kl";
			   Buffer md5str = time + MD5_KEY + pwd + salt;
			   Buffer md5 = Crypto::MD5(md5str);
			   TRACEI("md5 = %s", (char*)md5);
			   if (md5 == sign) {
				   return 0; // 登录成功！
			   }
			   return -6;
			}
			// 解析URI的时候，直接屏蔽 favicon.ico
			else if (uri == "favicon.ico") 
			{
				// 直接返回，不处理、不报错
				TRACEI("忽略浏览器 favicon.ico 请求");
				return 0;
			}
		}
		else if (parser.Method() == HTTP_POST) {
			//post 处理
		}
		return -7;
	}
	// 函数功能：根据登录返回值ret，生成HTTP响应报文，返回Buffer类型数据
	Buffer MakeResponse(int ret) {
		Json::Value root;
		root["status"] = ret;
		if (ret != 0) {
			root["message"] = "登录失败，可能是用户名或者密码错误！";
		}
		else {
			root["message"] = "success";
		}
		Buffer json = root.toStyledString();
		Buffer result= "HTTP/1.1 200 OK\r\n";
		time_t t;
		time(&t);// 获取当前时间戳
		tm* ptm = localtime(&t);// 转为本地时间结构体
		char temp[64] = "";
		// 按照HTTP标准格式格式化时间：星期, 日 月 年 时:分:秒 GMT
		strftime(temp, sizeof(temp), "%a, %d %b %G %T GMT\r\n", ptm);
		Buffer Date = Buffer("Date: ") + temp;
		Buffer Server = "Server: Edoyun/1.0\r\nContent-Type: text/html; charset=utf-8\r\nX-Frame-Options: DENY\r\n";
		snprintf(temp, sizeof(temp), "%d", json.size());//拼接数据长度
		Buffer Length = Buffer("Conten t-Length: ") + temp + "\r\n";
		Buffer Stub = "X-Content-Type-Options: nosniff\r\nReferrer-Policy: same-origin\r\n\r\n";
		result += Date + Server + Length + Stub + json;
		TRACEI("response: %s", (char*)result);
		return result;


	}
private:
	int ThreadFunc() {
		int ret = 0;
		EPEvents events;
		while (m_epoll != -1) {
			ssize_t size = m_epoll.WaitEvents(events);
			if (size < 0)break;
			if (size > 0) {
				for (ssize_t i = 0; i < size; i++)
				{
					if (events[i].events & EPOLLERR) {
						break;
					}
					else if (events[i].events & EPOLLIN) {
						CSocketBase* pClient = (CSocketBase*)events[i].data.ptr;
						if (pClient) {
							Buffer data;
							//接收到客户端数据
							ret = pClient->Recv(data);
							if (ret < 0) {
								TRACEW("ret= %d errno = %d msg = [%s]", ret, errno, strerror(errno));
								m_epoll.Del(*pClient);
								continue; 
							}
							if (m_recvcallback) {
								(*m_recvcallback)(pClient, data);
							}
						}
					}
				}
			}
		}
		return 0;
	}
private:
	CEpoll m_epoll;
	std::map<int, CSocketBase*> m_mapClients;
	CThreadPool m_pool;
	unsigned m_count;
	CDatabaseClient* m_db;
};