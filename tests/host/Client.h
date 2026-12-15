// Client falso (tests/host): sin datos que leer.
#pragma once
#include <Arduino.h>
class Client : public Print {
 public:
  virtual int available() { return 0; }
  virtual int read() { return -1; }
  virtual int read(uint8_t *, size_t) { return 0; }
  virtual uint8_t connected() { return 0; }
  virtual void stop() {}
};
