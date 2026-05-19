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

extern "C" {
#include <errno.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <stdio.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/stat.h>
}

#include <atomic>
#include <cassert>
#include <fr/shm/API.h>
#include <stdexcept>

namespace fr::shm {

  /**
   * Queue creates an IPC shared memory segment which
   * can be used to communicate between two processes on
   * a system.
   *
   * ShmQueue should have exactly one reading process
   * and exactly one writing process while it is in use.
   *
   * This acts as a circular buffer, so you can always read
   * and write with it as long as there are bytes available.
   *
   */
  
  class Queue : public QueueApi {

    // Size including the head/tail pointers
    size_t _actualSize;
    // Size of queue. This is populated automatically
    // for the consumer.
    size_t _size;
    // Size mask used for buffer read/write operations
    size_t _sizeMask;
    // File descriptor for the shared memory queue
    int _fd;
    // Once the shared memory segment is created
    // head and tail will be placed at the start
    // of the buffer. Queue will allocate
    // the amount of space you request PLUS the
    // size of these two std::atomic<size_t>
    // so you will have the number of uint8_ts you
    // requested in the buffer.
    std::atomic<size_t>* _head;
    std::atomic<size_t>* _tail;
    // Entire buffer including head/tail
    uint8_t* _buffer;
    // Actual start of buffer (_buffer + (sizeof(std::atomic<size_t>*) * 2))
    uint8_t* _start;

    // Key used to create the queue. This needs to be the same
    // for producer and consumer so that the shared memory can
    // be found.
    std::string _key;

    // Indicates that this object created the queue, so it
    // should also be responsible for deleting it.
    bool _unlink;

    /**
     * Clean up the shared memory when the object
     * is destroyed
     */
    
    void cleanup() {
      if (-1 != _fd) {
        munmap(_buffer, _size);
        close(_fd);
        if (_unlink) {
          shm_unlink(_key.c_str());
        }
      }
    }

    /**
     * Common setup for create/open
     *
     * At this point, _fd, _size and _actualSize and _unlink should be set
     */

    void setup() {
      // Now the fun begins!
      // Yes, this is a C style cast. Yes, I'm OK with that.
      _buffer = (uint8_t *) mmap(NULL, _actualSize, PROT_READ | PROT_WRITE, MAP_SHARED, _fd, 0);
      if (MAP_FAILED == _buffer) {
        // or not
        perror("mmap");
        close(_fd);
        if (_unlink) {
          shm_unlink(_key.c_str()); // Nice try though
        }
        _fd = -1;
        throw std::runtime_error("mmap error");
      }
      // Set start to offset past head and tail
      _start = _buffer + (sizeof(std::atomic<size_t>*) * 2);
      // Construct atomic head tail pointers at the start of the
      // buffer
      _head = new(_buffer) std::atomic<size_t>(0);
      _tail = new(_buffer + sizeof(std::atomic<size_t>*)) std::atomic<size_t>(0);
    }

  public:

    Queue(std::string key) :
      _actualSize(0l),
      _size(0l),
      _sizeMask(0l),
      _fd(-1),
      _head(nullptr),
      _tail(nullptr),
      _buffer(nullptr),
      _start(nullptr),
      _key(key),
      _unlink(false)
    {}
    
    virtual ~Queue() {
      cleanup();
    }

    /**
     * Create must be called by only one process (Usually the producer)
     * Other process should call open.
     *
     * This adds the size of the head/tail pointers to the size
     * you requested, so if you use some system size max constant
     * it will probably end up requesting too large of a buffer.
     *
     * Size must be a power of two for my indexing to work correctly
     * in all casees.
     *
     * @param File mode to create the segment
     *        common ones:
     *        0666 - All readwrite
     *        0660 - User/Group readwrite
     *        0600 - User readwrite
     * @param Size of buffer
     0600 common ones)
     */
    
    void create(mode_t createMode, size_t size) {
      // Size must be a power of 2
      assert((size & (size - 1)) == 0);
      _fd = shm_open(_key.c_str(), O_CREAT | O_RDWR, createMode);
      if (-1 == _fd) {
        perror("shm_open");
        throw std::runtime_error("Error opening shared memory");
      }
      // Resize memory segment to requested size
      _actualSize = size + (sizeof(std::atomic<size_t>*) * 2);
      if (ftruncate(_fd, _actualSize) == -1) {
        // or not
        perror("ftruncate");
        close(_fd);       
        shm_unlink(_key.c_str()); // NO MEMORY QUEUE FOR YOU!       
        _fd = -1;
        throw std::runtime_error("Error resizing shared memory segment");
      }
      _size = size;
      _sizeMask = _size - 1;
      _unlink = true;
      // Call common setup to set up buffers
      setup();
    };

    /**
     * Opens queue for use without creating it. Must be called by only
     * one process (Usually the consumer). Other process should call create.
     *
     * @param File Mode to open with
     */

    void open(mode_t openMode) {
      // Buffer for fstat call
      struct stat statBuf;
      _fd = shm_open(_key.c_str(), O_RDWR, openMode);
      if (-1 == _fd) {
        perror("shm_open");
        throw std::runtime_error("Error opening shared memory (Has it been created yet?)");
      }
      // Query size
      if (-1 == fstat(_fd, &statBuf)) {
        perror("fstat");
        close(_fd);
        throw std::runtime_error("Error querying file descriptor (Are create/open permissions correct?");
      }
      _actualSize = statBuf.st_size;
      _size = _actualSize - (sizeof(std::atomic<size_t>*) * 2);
      _sizeMask = _size - 1;
      // Call common setup to set up the buffers
      setup();
    }

    /**
     * Write bytes to buffer.
     *
     * @param Bytes to write
     * @param Number of bytes to write
     *
     * @return true - bytes were written
     *         false - bytes were NOT written - retry later.
     */
    bool write(uint8_t *bytes, size_t &len) override {
      size_t head = _head->load(std::memory_order::relaxed);
      size_t tail = _tail->load(std::memory_order::acquire);
      size_t stored = head - tail;
      if (len > (_size - stored)) {
        return false;
      }
      size_t index = head & _sizeMask;
      size_t toActualEnd = _size - index;
      size_t toEndWindow = std::min(len, toActualEnd);
      // Rest of bytes to be written to _start
      size_t restWindow = len - toEndWindow;
      memcpy(_start + index, bytes, toEndWindow);
      if (restWindow > 0) {
        memcpy(_start, bytes + toEndWindow, restWindow);
      }
      _head->store(head + len, std::memory_order::release);
      return true;
    }

    /**
     * Read from queue to buffer
     *
     * @param buffer
     * @param Number of bytes to read
     *
     * @return True - len bytes read to buffer
     *         False - Not enough bytes in queue. Try again later.
     */
    
    bool read(uint8_t *buffer, size_t &len) override {
      size_t tail = _tail->load(std::memory_order::relaxed);
      size_t head = _head->load(std::memory_order::acquire);
      size_t stored = head - tail;
      if (len > stored) {
        // Not enough bytes, come back later
        return false;
      }
      size_t index = tail & _sizeMask;
      size_t toActualEnd = _size - index;
      size_t toEndWindow = std::min(len, toActualEnd);
      // Number of bytes to be read from _start
      size_t restWindow = len - toEndWindow;
      memcpy(buffer, _start + index, toEndWindow);
      if (restWindow > 0) {
        memcpy(buffer + toEndWindow, _start, restWindow);
      }
      _tail->store(tail + len, std::memory_order::release);
      return true;
    }
    
  };
  
}
