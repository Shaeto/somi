#ifndef NSSOMI_ZIP_STREAM_WRAPPER_H
#define NSSOMI_ZIP_STREAM_WRAPPER_H

#include <stddef.h>

class SomiZipStreamWrapper
{
public:
    enum class SeekDir
    {
        beg,
        cur,
        end
    };
    virtual bool good() = 0;
    virtual ssize_t gcount() const = 0;
    // write-related operations
    virtual SomiZipStreamWrapper& write(const char* s, size_t n) = 0;
    virtual SomiZipStreamWrapper& seekp(ssize_t off, SeekDir dir) = 0;
    virtual ssize_t tellp() = 0;
    // read-related operations
    virtual SomiZipStreamWrapper& read(char* s, size_t n) = 0;
    virtual SomiZipStreamWrapper& seekg(ssize_t off, SeekDir dir) = 0;
    virtual ssize_t tellg() = 0;
    virtual ~SomiZipStreamWrapper(){};
};

#endif