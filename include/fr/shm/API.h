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

namespace fr::shm {

  /**
   * Defines a Queue API such that anything that implements
   * the API can be used as a queue.
   */

  class QueueApi {
  public:
    QueueApi() = default;
    virtual ~QueueApi() {}

    /**
     * Write bytes to queue. Returns false if there was
     * not enough space to write. No bytes were written
     * if false is returned.
     *
     * @param Buffer of bytes to be copied into the queue
     * @param Size of buffer
     */    
    virtual bool write(uint8_t *bytes, size_t &len) = 0;

    /**
     * Read bytes from queue. Returns false if there were
     * not enough bytes to read. No bytes are read if false
     * is returned.
     *
     * @param Buffer to copy read bytes out of the queue.
     * @param Number of bytes to read
     */
    virtual bool read(uint8_t *btyes, size_t &len) = 0;
  };
  
}
