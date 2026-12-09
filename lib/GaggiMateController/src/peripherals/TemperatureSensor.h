#ifndef TEMPERATURESENSOR_H
#define TEMPERATURESENSOR_H

constexpr double MAX_SAFE_TEMP = 170.0;

class TemperatureSensor {
  public:
    virtual ~TemperatureSensor() = default;
    virtual float read();
#ifdef ARDUINO_ARCH_STM32
    virtual float safetyTemperature() { return read(); }
#endif
    virtual bool isErrorState();
    virtual void setup();
};

#endif // TEMPERATURESENSOR_H
