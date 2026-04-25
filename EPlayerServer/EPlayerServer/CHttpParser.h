#pragma once
#include"Public.h"
#include "http_parser.h"
#include <map>
//用面向对象的方式封装 C 语言的 http_parser 库，
// 让使用者不需要关心底层的 C 接口细节。
class CHttpParser
{
private:
	http_parser m_parser;  //c风格HTTP消息解析器
	http_parser_settings m_settings; // C 库的“回调函数表”
	std::map<Buffer, Buffer> m_HeaderValues; //存储所有的 HTTP 头部字段
	Buffer m_status; //存储 HTTP 响应状态
	Buffer m_url; //存储 HTTP 请求行中的 URL 路径
	Buffer m_body; //存储 HTTP 消息体（Body
	bool m_complete;//记一个完整的 HTTP 报文是否已经解析完毕。
	Buffer m_lastField;//时缓存上一个解析到的头部字段名

public:
	CHttpParser();
	~CHttpParser();
	CHttpParser(const CHttpParser& http);
	CHttpParser& operator=(const CHttpParser& http);
public:
	size_t Parser(const Buffer& data);
	//GET POST ... 参考http_parser.h HTTP_METHOD_MAP宏
	unsigned Method() const { return m_parser.method; }//来获取当前 HTTP 请求的类型，告诉你客户端是 GET、POST、PUT、DELETE 中的哪一种，业务逻辑全靠它判断！
	const std::map<Buffer, Buffer>& Headers() { return m_HeaderValues; }
	const Buffer& Status() const { return m_status; }
	const Buffer& Url() const { return m_url; }
	const Buffer& Body() const { return m_body; }
	unsigned Errno() const { return m_parser.http_errno; }


protected:
	static int OnMessageBegin(http_parser* parser);
	static int OnUrl(http_parser* parser, const char* at, size_t length);
	static int OnStatus(http_parser* parser, const char* at, size_t length);
	static int OnHeaderField(http_parser* parser, const char* at, size_t length);
	static int OnHeaderValue(http_parser* parser, const char* at, size_t length);
	static int OnHeadersComplete(http_parser* parser);
	static int OnBody(http_parser* parser, const char* at, size_t length);
	static int OnMessageComplete(http_parser* parser);
	int OnMessageBegin();
	int OnUrl(const char* at, size_t length);
	int OnStatus(const char* at, size_t length);
	int OnHeaderField(const char* at, size_t length);
	int OnHeaderValue(const char* at, size_t length);
	int OnHeadersComplete();
	int OnBody(const char* at, size_t length);
	int OnMessageComplete();
};

//网址解析器
class UrlParser {
public:
	UrlParser(const Buffer& url);
	~UrlParser() {}
	int Parser();//解析
	Buffer operator[](const Buffer& name)const;
	Buffer Protocol()const { return m_protocol; }
	Buffer Host()const { return m_host; }
	//默认返回80
	int Port()const {  return m_port; }
	void SetUrl(const Buffer& url);
	const Buffer Uri()const { return m_uri; }
private:
	Buffer m_url;
	Buffer m_protocol;//协议
	Buffer m_host;//域名
	Buffer m_uri;
	int m_port;
	std::map<Buffer, Buffer> m_values;
};
