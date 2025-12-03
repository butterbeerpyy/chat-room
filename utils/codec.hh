// utils/codec.hh
#ifndef _CODEC_H_
#define _CODEC_H_

#include <string>
#include <vector>

class Codec {
 private:
    // 缓冲区：用于存储上次接收但未完全解析的字节流
    std::string _buffer; 

 public:
    Codec();
    ~Codec();

    std::string encode(const std::string &msg);
    std::vector<std::string> decode(const std::string &str);
};

#endif