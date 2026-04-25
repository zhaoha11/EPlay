#include "Crypto.h"

#include <openssl/md5.h>

Buffer Crypto::MD5(const Buffer& text)
{
    Buffer result;
    Buffer data(16);
    MD5_CTX md5; //创建一个 MD5 上下文（用来计算的工具）
    MD5_Init(&md5);
    MD5_Update(&md5, text, text.size());//把你要加密的文本丢进去计算
    MD5_Final(data, &md5);//到 16 字节二进制 MD5→ 存在 data 里
    char temp[3] = "";
    for (size_t i = 0; i < data.size(); i++)
    {
        snprintf(temp, sizeof(temp), "%02x", data[i] & 0xFF);
        result += temp;
    }
    return result;
}
