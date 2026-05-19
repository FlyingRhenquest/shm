/**
 * Copyright 2026 Bruce Ide
 *
 *  Licensed under the Apache License, Version 2.0 (the "License");
 *  you may not use this file except in compliance with the License.
 *  You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 *  Unless required by applicable law or agreed to in writing, software
 *  distributed under the License is distributed on an "AS IS" BASIS,
 *  WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 *  See the License for the specific language governing permissions and
 *  limitations under the License.
 */

#pragma once

#include <fr/shm/API.h>
#include <fr/shm/Queue.h>
#include <memory>

namespace fr::shm {

  /**
   * SizeProtocol wraps a Queue, writes the number of bytes
   * being written as a size_t each time it writes and reads
   * a size_t prior to each read to know how many bytes to
   * read.
   *
   * SizeProtocol should be created with an expected max
   * buffer len. When write is called for the first time
   * it will allocate a buffer of maxLen + sizeof(size_t)
   * for internal use.
   */

  class SizeProtocol : public QueueApi {
    std::unique_ptr<QueueApi> _queue;
    size_t _maxBufLen;
    uint8_t* _buffer;
    uint8_t* _dataStart;
  public:
    SizeProtocol(std::unique_ptr<QueueApi> q, size_t maxLen ) :
      _queue(std::move(q)),
      _maxBufLen(maxLen),
      _buffer(nullptr),
      _dataStart(nullptr)
    {}
    virtual ~SizeProtocol()
    {
      if (_buffer) {
        free(_buffer);
      }
    }

    bool write(uint8_t *bytes, size_t &len) override {
      if (nullptr == _buffer) {
        _buffer = (uint8_t *) malloc(_maxBufLen + sizeof(size_t));
        _dataStart = _buffer + sizeof(size_t);
      }
      if (len > _maxBufLen) {
        throw std::runtime_error("Data to write is larger than allocated max buffer size.");
      }
      
      memcpy(_buffer, &len, sizeof(size_t));
      memcpy(_dataStart, bytes, len);
      size_t dataLen = len + sizeof(size_t);
      return _queue->write(_buffer, dataLen);
    }

    /**
     * This read will modify the length passed to it to reflect the
     * actual number of bytes read.
     */

    bool read(uint8_t *bytes, size_t &len) override {
      size_t dataLen = 0l;
      size_t sizeTLen = sizeof(size_t);
      bool ret = _queue->read((uint8_t *)&dataLen, sizeTLen);      
      if (!ret) {
        return ret;
      }
      if (dataLen > len) {
        throw std::runtime_error("Next data is larger than provided buffer");
      }

      len = dataLen;
              
      return _queue->read(bytes, len);
    }
    
  };
  
}
