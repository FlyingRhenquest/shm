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
#include <iostream>
#include <string>
#include <string.h>

const std::string SHMQUEUE_TEST_KEY{"/shmqueue"};

// Verify we can create/open

TEST(QueueTests, CreateOpen) {
  fr::shm::Queue producer(SHMQUEUE_TEST_KEY);
  fr::shm::Queue consumer(SHMQUEUE_TEST_KEY);
  bool exceptionCaught = false;

  try {
    producer.create(0660, 16);
    consumer.open(0660);
  } catch (std::exception& e) {
    std::cout << e.what() << std::endl;
    exceptionCaught = true;
  }
  ASSERT_FALSE(exceptionCaught);
}

// Verify we can do a basic read/write
// * Empty Queue starting out
// * Plenty of room in quuee
// * Small test buffer

TEST(QueueTests, BasicReadWrite) {
  fr::shm::Queue producer(SHMQUEUE_TEST_KEY);
  fr::shm::Queue consumer(SHMQUEUE_TEST_KEY);
  char buffer[6];
  producer.create(0660, 16);
  consumer.open(0660);
  size_t writeLen = 6;
  size_t readLen = 6;
  ASSERT_TRUE(producer.write((uint8_t*) "12345", writeLen));
  ASSERT_TRUE(consumer.read((uint8_t*) buffer, readLen));
  ASSERT_EQ(strncmp(buffer, "12345", readLen), 0);
}

// Verify we can't write too many bytes into the queue

TEST(QueueTests, WriteOverflow) {
  fr::shm::Queue producer(SHMQUEUE_TEST_KEY);
  fr::shm::Queue consumer(SHMQUEUE_TEST_KEY);
  char buffer[6];
  producer.create(0660, 16);
  consumer.open(0660);
  size_t writeLen = 6;
  size_t readLen = 6;
  ASSERT_TRUE(producer.write((uint8_t*) "12345", writeLen));
  // Write some more bytes
  ASSERT_TRUE(producer.write((uint8_t*) "12345", writeLen));
  // Try to write some more bytes
  ASSERT_FALSE(producer.write((uint8_t*) "12345", writeLen));
  // I should be able to write 4 more though
  writeLen = 4;
  ASSERT_TRUE(producer.write((uint8_t*) "1234", writeLen)); // Null terminator not written
  // If we read 5 bytes now...
  readLen = 5;
  ASSERT_TRUE(consumer.read((uint8_t*) buffer, readLen));
  // We can write some more?
  writeLen = 5;
  ASSERT_TRUE(producer.write((uint8_t*) "12345", writeLen));
}

// Verify read/write and rewinding work

TEST(QueueTests, ReadWriteRewinding) {
  fr::shm::Queue producer(SHMQUEUE_TEST_KEY);
  fr::shm::Queue consumer(SHMQUEUE_TEST_KEY);
  uint8_t buffer[16];
  producer.create(0660, 16);
  consumer.open(0660);

  size_t writeLen = 16;
  size_t readLen = 1;
  
  ASSERT_TRUE(producer.write((uint8_t*) "0123456789012345", writeLen));
  writeLen = 1;
  // We can't write any more bytes
  ASSERT_FALSE(producer.write((uint8_t*) "1", writeLen));
  // If we read 1 here, we should be able to write 1, though
  ASSERT_TRUE(consumer.read(buffer, readLen));
  ASSERT_TRUE(producer.write((uint8_t*) "1", writeLen));
}

TEST(QueueTests, Data) {
  fr::shm::Queue producer(SHMQUEUE_TEST_KEY);
  fr::shm::Queue consumer(SHMQUEUE_TEST_KEY);

  uint8_t buffer[] = "The quick brown fox something something danger zone";
  uint8_t readBuffer[2048];

  producer.create(0660, 2048);
  consumer.open(0660);

  size_t buflen = sizeof(buffer);
  producer.write(buffer, buflen);
  consumer.read(readBuffer, buflen);
  ASSERT_EQ(memcmp(buffer, readBuffer, buflen), 0);
}
