#pragma once
#include<string>
#include<string.h>
class Buffer :public std::string {
public:
	Buffer() :std::string(){}
	Buffer(size_t size) :std::string() { resize(size); }
	Buffer(const std::string& str) :std::string(str) {}
	Buffer(const char* str) :std::string(str) {}
	Buffer(const char* str, size_t len) :std::string() {
		resize(len);
		memcpy((char*)c_str(), str, len);
	}
	Buffer(const char* begin, const char* end) :std::string() {
		long int len = end - begin;
		if (len > 0) {
			resize(len);
			memcpy((char*)c_str(), begin, len);
		}
	}
	operator void* () { return (char*)c_str(); }
	operator char* () { return (char*)c_str(); }
	operator unsigned char* () { return (unsigned char*)c_str(); }
	operator char* () const { return (char*)c_str(); }
	operator const char* () const { return c_str(); }
	operator const void* () const { return c_str(); }
	Buffer& operator=(const std::string& str) {
		std::string::operator=(str);
		return *this;//支持链式赋值
	}
	Buffer& operator=(const char* c) {
		std::string::operator=(c);
		return *this;//支持链式赋值
	}
};
