
/**
 * Copyright 2026 Bruce Ide
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * Launch a producer process that reads a gigabyte of /dev/random
 * data, computes its sha256 checksum and uses the shmqueue to send
 * the checksum to the consumer. Then write random-sized data chunks
 * to queue until the random data is exhausted and verify the
 * checksums match on the consumer side.
 *
 * Data protocol: We'll use SizeProtocol here to write sizes at the
 * front of each chunk of data that we write. Read will try to read
 * a size_t and then read size_t bytes next.
 */

#include <chrono>
#include <iostream>
#include <fr/shm/Queue.h>
#include <fr/shm/SizeProtocol.h>
#include <gtest/gtest.h>
#include <iomanip>
#include <memory>
#include <openssl/evp.h>
#include <openssl/sha.h>
#include <random>
#include <string>
#include <thread>

extern "C" {
#include <errno.h>
#include <sys/wait.h>
#include <stdlib.h>
#include <unistd.h>
}


void printHash(uint8_t *hash) {
  for (int i = 0 ; i < SHA256_DIGEST_LENGTH; ++i) {
    std::cout << std::hex << std::setw(2) << std::setfill('0') << (int)hash[i];
  }
  std::cout << std::dec << std::endl;
}

// Fork and run this process with a producer and the pid of the
// parent.  Will do its thing and then waitpid on the parent to exit.

void producerProcess(std::unique_ptr<fr::shm::SizeProtocol> producer, pid_t pid) {
  // 1GB of RAM
  size_t dataLen = 1 << 30;
  uint8_t *randomData;
  randomData = (uint8_t *) malloc(dataLen);
  // Use /dev/urandom to avoid running the universe
  // out of entropy.
  int fd = open("/dev/urandom", O_RDONLY);
  if (fd < 0) {
    perror("open");
    free(randomData);
    exit(1);
  }  
  size_t bytesRead = read(fd, randomData, dataLen);
  ASSERT_EQ(bytesRead, dataLen);
  std::cout << "Read " << bytesRead << " bytes from /dev/urandom" << std::endl;
  // Compute sha5sum hash of our data
  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  uint8_t hash[EVP_MAX_MD_SIZE];
  unsigned int hashlen = 0l;
  size_t len = 0l;
  
  EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
  EVP_DigestUpdate(ctx, randomData, dataLen);
  EVP_DigestFinal_ex(ctx, hash, &hashlen);
  EVP_MD_CTX_free(ctx);

  std::cout << "Child hash len: " << hashlen << std::endl;
  std::cout << "Child hash: ";
  printHash(hash);
  
  // Send Hash to far side
  std::cout << "Writing digest" << std::endl;
  len = SHA256_DIGEST_LENGTH;
  producer->write(hash, len);

  // We'll write random blocks from 37 to 1024 bytes into the queue until we have no bytes left.
  std::random_device r;
  std::mt19937 rng(r());
  std::uniform_int_distribution<std::mt19937::result_type> getRandom(37, 1024);
  uint8_t *data = randomData;
  size_t blockCtr = 0l;
  size_t writeRetries = 0l;
  while(dataLen) {
    size_t nextblk = getRandom(rng);
    if (nextblk > dataLen) {
      nextblk = dataLen;
    }
    if (producer->write(data, nextblk)) {
      data += nextblk;
      dataLen -= nextblk;
      blockCtr++;
    } else {
      writeRetries++;
    }
  }
  std::cout << "Child wrote " << blockCtr << " random-sized blocks of data" << std::endl;
  std::cout << "Write retries: " << writeRetries << std::endl;
  // We can free randomdata now
  free(randomData);
  int status;
  waitpid(pid, &status, 0);
  exit(0);
}

TEST(TwoProcessDataIntegrity, DataTest) {
  size_t expectedBytes = 1 << 30;
  const std::string TEST_KEY{"/IntegrityTest"};
  EVP_MD_CTX* ctx = EVP_MD_CTX_new();
  uint8_t childHash[EVP_MAX_MD_SIZE];
  uint8_t myHash[EVP_MAX_MD_SIZE];
  unsigned int childHashLen = EVP_MAX_MD_SIZE;
  unsigned int myHashLen = 0l;
  size_t maxBufLen = 2048;
  uint8_t buffer[2048];
  size_t readBytes = maxBufLen;
  auto producer = std::make_unique<fr::shm::Queue>(TEST_KEY);
  auto consumer = std::make_unique<fr::shm::Queue>(TEST_KEY);

  // Create producer with a megabyte of buffer
  producer->create(0660, 1 << 20);
  consumer->open(0660);

  auto pproto = std::make_unique<fr::shm::SizeProtocol>(std::move(producer), 2048);
  fr::shm::SizeProtocol cproto(std::move(consumer), 2048);
  pid_t parent = getpid();
  
  int childPid = fork();
  if (0 == childPid) {
    producerProcess(std::move(pproto), parent);
    exit(0);
  }

  EVP_DigestInit_ex(ctx, EVP_sha256(), nullptr);
  // Read hash from shm
  bool gothash = false;
  size_t len = maxBufLen;
  
  gothash = cproto.read(childHash, len);
  while(!gothash) {
    len = maxBufLen;
    gothash = cproto.read(childHash, len);
  }
  childHashLen = len;
  ASSERT_GT(childHashLen, 0);
  ASSERT_EQ(childHashLen, len);
  std::cout << "Hash from child: ";
  printHash(childHash);

  size_t readCounter = 0l;
  size_t max = 1 << 30;

  while (readCounter < max) {
    readBytes = maxBufLen;
    bool readSuccess = cproto.read(buffer, readBytes);
    if (readSuccess) {
      EVP_DigestUpdate(ctx, buffer, readBytes);
      readCounter += readBytes;
    }
  }
  std::cout << "Child finished reading data" << std::endl;

  EVP_DigestFinal_ex(ctx, myHash, &myHashLen);
  EVP_MD_CTX_free(ctx);  
  
  ASSERT_EQ(childHashLen, myHashLen);

  std::cout << "Child hash: ";
  printHash(childHash);
  std::cout << "   My hash: ";
  printHash(myHash);
  
  ASSERT_EQ(memcmp(childHash, myHash, myHashLen), 0);  
}

// Straight up throughput test
// We'll reuse the child process because it's easy, but
// we'll just recieve the data on this side and time
// how long it takes to receive the gigabyte of data

TEST(TwoProcessDataIntegrity, Throughput) {
  size_t expectedBytes = 1 << 30;
  const std::string TEST_KEY{"/ThroughputTest"};
  size_t maxBufLen = 2048;
  uint8_t buffer[2048];
  uint8_t childHash[EVP_MAX_MD_SIZE];
  size_t readBytes = maxBufLen;
  auto producer = std::make_unique<fr::shm::Queue>(TEST_KEY);
  auto consumer = std::make_unique<fr::shm::Queue>(TEST_KEY);
  // Same 1MB buffer
  producer->create(0660, 1 << 20);
  consumer->open(0660);

  auto pproto = std::make_unique<fr::shm::SizeProtocol>(std::move(producer), 2048);
  fr::shm::SizeProtocol cproto(std::move(consumer), 2048);

  pid_t parent = getpid();
  int childPid = fork();
  if (0 == childPid) {
    producerProcess(std::move(pproto), parent);
    exit(0);
  }
  
  size_t len = maxBufLen;
  bool gothash = cproto.read(childHash, len);
  
  while(!gothash) {
    len = maxBufLen;
    gothash = cproto.read(childHash, len);
  }
  // Start the clock as soon as we receive the hash
  auto start = std::chrono::steady_clock::now();
  size_t readCounter = 0;
  size_t max = 1 << 30;

  while(readCounter < max) {
    readBytes = maxBufLen;
    bool readSuccess = cproto.read(buffer, readBytes);
    if (readSuccess) {
      readCounter += readBytes;
    }
  }
  auto end = std::chrono::steady_clock::now();
  auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
  std::cout << "Transferred " << readCounter << " bytes in " << duration.count() << " ms" << std::endl;
  
}
