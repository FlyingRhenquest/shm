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

#include <gtest/gtest.h>
#include <fr/shm/Queue.h>
#include <fr/shm/SizeProtocol.h>

const std::string SIZE_TEST_KEY{"/sizetest"};

TEST(SizeProtocol, getPut) {
  auto producer = std::make_unique<fr::shm::Queue>(SIZE_TEST_KEY);
  auto consumer = std::make_unique<fr::shm::Queue>(SIZE_TEST_KEY);

  producer->create(0660, 64);
  consumer->open(0660);
  fr::shm::SizeProtocol p(std::move(producer), 64);
  fr::shm::SizeProtocol c(std::move(consumer), 64);

  // Note that size_protocol will change this to the
  // number of bytes read when we read. If we were
  // doing multiple read/writes, we'd want to preserve
  // the actual length of our buffer somewhere.
  size_t readBuflen = 32;
  char writeBuffer[]{"012345678901234567890"};
  size_t writeBufferLen = sizeof(writeBuffer);
  char readBuffer[32];

  p.write((uint8_t*)writeBuffer, writeBufferLen);
  c.read((uint8_t*) readBuffer, readBuflen);
  ASSERT_EQ(memcmp(writeBuffer, readBuffer, readBuflen), 0);
}

// Rotate some text through a queue for a few iterations
// and see if it holds up
TEST(SizeProtocol, RotatingText) {
  auto producer = std::make_unique<fr::shm::Queue>(SIZE_TEST_KEY);
  auto consumer = std::make_unique<fr::shm::Queue>(SIZE_TEST_KEY);

  producer->create(0660, 32);
  consumer->open(0660);
  // 20 character sample string to run through queue
  uint8_t sampleText[] = {"0123456789ABCDEFGHI"};
  uint8_t recvBuffer[20];

  fr::shm::SizeProtocol p(std::move(producer), 30);
  fr::shm::SizeProtocol c(std::move(consumer), 30);

  for (int cycle = 0; cycle < 64; ++cycle) {
    size_t buflen = 20;
    p.write(sampleText, buflen);
    c.read(recvBuffer, buflen);
    ASSERT_EQ(memcmp(sampleText, recvBuffer, 20), 0);
  }
  
}
