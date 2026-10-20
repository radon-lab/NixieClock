#define RTC_ADDR 0x68 //адрес RTC DS3231

#define RTC_CHECK_OSF 0x00 //проверить флаг OSF
#define RTC_CLEAR_OSF 0x01 //проверить и очистить флаг OSF

#define RTC_TIME_REG 0x00 //регистр времени
#define RTC_CONTROL_REG 0x0E //регистр управления
#define RTC_STATUS_REG 0x0F //регистр состояния
#define RTC_AGING_REG 0x10 //регистр старения

enum {
  RTC_ONLINE, //модуль работает нормально
  RTC_BAT_LOW, //разряжена батарея
  RTC_NOT_FOUND //модуль не обнаружен
};

uint8_t rtc_status = RTC_NOT_FOUND; //состояние модуля RTC
int8_t rtc_aging = 0; //коррекция модуля RTC

//---------------------------------Распаковка регистра-------------------------------------
uint8_t unpackREG(uint8_t data) //распаковка регистра
{
  return ((data >> 4) * 10 + (data & 0x0F)); //возвращаем результат
}
//---------------------------------Запаковка регистра--------------------------------------
uint8_t packREG(uint8_t data) //запаковка регистра
{
  return (((data / 10) << 4) | (data % 10)); //возвращаем результат
}
//----------------------------------Онлайн статус rtc--------------------------------------
boolean rtcGetFoundStatus(void) {
  return (boolean)(rtc_status != RTC_NOT_FOUND);
}
//----------------------------Статус нормальной работы rtc---------------------------------
boolean rtcGetNormalStatus(void) {
  return (boolean)(rtc_status == RTC_ONLINE);
}
//-------------------------------Чтение коррекции хода-------------------------------------
boolean rtcReadAging(void) //чтение коррекции хода
{
  if (twi_requestFrom(RTC_ADDR, RTC_AGING_REG)) return 1; //модуль RTC не отвечает
  rtc_aging = twi_read_byte(TWI_NACK); //записываем результат
  twi_write_stop(); //конец передачи
  return 0; //выходим
}
//-------------------------------Запись коррекции хода-------------------------------------
boolean rtcWriteAging(void) //запись коррекции хода
{
  if (twi_beginTransmission(RTC_ADDR)) return 1; //модуль RTC не отвечает
  twi_write_byte(RTC_AGING_REG); //устанавливаем адрес записи
  twi_write_byte(rtc_aging); //записываем коррекцию хода
  twi_write_stop(); //остановка шины wire
  return 0; //выходим
}
//--------------------------------Проверка флага OSF--------------------------------------
uint8_t rtcGetOSF(boolean mode) //проверка флага OSF
{
  if (twi_requestFrom(RTC_ADDR, RTC_STATUS_REG)) return 1; //модуль RTC не отвечает

  uint8_t statReg = twi_read_byte(TWI_NACK); //прочитали регистр статуса

  if ((statReg & 0xF0) == 0x80) { //проверяем установлен ли флаг OSF
    rtc_status = RTC_BAT_LOW; //установили ошибку осцилятора модуля RTC
    if (mode) { //если нужно очистить флаг OSF
      if (twi_beginTransmission(RTC_ADDR)) return 1; //модуль RTC не отвечает
      twi_write_byte(RTC_STATUS_REG); //устанавливаем адрес записи
      twi_write_byte(statReg & 0x7F); //очищаем флаг OSF и отправляем настройку
    }
    return 2; //выходим
  }

  return 0; //выходим
}
//-----------------------------------Настройка SQW-----------------------------------------
boolean rtcSetSQW(void) //настройка SQW
{
  if (!twi_requestFrom(RTC_ADDR, RTC_CONTROL_REG)) { //запрашиваем чтение данных
    uint8_t ctrlReg = twi_read_byte(TWI_NACK) & 0xE3; //выключаем INTCON и устанавливаем частоту 1Гц

    if (!twi_beginTransmission(RTC_ADDR)) { //отправляем данные
      twi_write_byte(RTC_CONTROL_REG); //устанавливаем адрес записи
      twi_write_byte(ctrlReg); //отправляем настройку SQW
      return 0; //выходим
    }
  }
  return 1; //модуль RTC не отвечает
}
//----------------------------Настройка конфигурации чипа---------------------------------
boolean rtcSetConfig(void) //настройка конфигурации чипа
{
  if (!twi_requestFrom(RTC_ADDR, RTC_CONTROL_REG)) { //запрашиваем чтение данных
    uint8_t ctrlReg = twi_read_byte(TWI_ACK) & 0x3C; //отключаем EOSC и BBSQW
  uint8_t statReg = twi_read_byte(TWI_NACK) & 0x84; //отключаем 32K

    if (!twi_beginTransmission(RTC_ADDR)) { //отправляем данные
      twi_write_byte(RTC_CONTROL_REG); //устанавливаем адрес записи
      twi_write_byte(ctrlReg); //отправляем настройку control регистра
      twi_write_byte(statReg); //отправляем настройку status регистра
      return 0; //выходим
    }
  }
  return 1; //модуль RTC не отвечает
}
//-------------------------------Отправить время в RTC------------------------------------
boolean rtcSendTime(void) //отправить время в RTC
{
  if (!twi_beginTransmission(RTC_ADDR)) { //отправляем данные
    twi_write_byte(RTC_TIME_REG); //устанавливаем адрес записи
    twi_write_byte(packREG(mainTime.second)); //отправляем секунды
    twi_write_byte(packREG(mainTime.minute)); //отправляем минуты
    twi_write_byte(packREG(mainTime.hour)); //отправляем часы
    twi_write_byte(0); //пропускаем день недели
    twi_write_byte(packREG(mainDate.day)); //отправляем дату
    twi_write_byte(packREG(mainDate.month)); //отправляем месяц
    twi_write_byte(packREG(mainDate.year - 2000)); //отправляем год
    if (!twi_error()) { //если передача была успешной
      return 0; //выходим
    }
  }
  return 1; //модуль RTC не отвечает
}
//------------------------------Запрашиваем время из RTC------------------------------------
uint8_t rtcGetTime(boolean mode) //запрашиваем время из RTC
{
  uint8_t status = rtcGetOSF(mode); //проверка флага OSF
  if (!status) { //если модуль на связи
    if (!twi_requestFrom(RTC_ADDR, RTC_TIME_REG)) { //запрашиваем чтение
      mainTime.second = unpackREG(twi_read_byte(TWI_ACK)); //получаем секунды
      mainTime.minute = unpackREG(twi_read_byte(TWI_ACK)); //получаем минуты
      mainTime.hour = unpackREG(twi_read_byte(TWI_ACK)); //получаем часы
      twi_read_byte(TWI_ACK); //пропускаем день недели
      mainDate.day = unpackREG(twi_read_byte(TWI_ACK)); //получаем дату
      mainDate.month = unpackREG(twi_read_byte(TWI_ACK)); //получаем месяц
      mainDate.year = unpackREG(twi_read_byte(TWI_NACK)) + 2000; //получаем год
      if (!twi_error()) { //если передача была успешной
        if (timeGetValidState()) sensorTimer = 0; //обновляем состояние микроклимата
        timeSetState(0x03); //установили флаги актуального времени
        return 0; //выходим
      }
    }
    return 1; //модуль RTC не отвечает
  }

  return status; //возвращаем статус
}
//-------------------------------Инициализируем модуль RTC------------------------------------
uint8_t rtcInitTime(void) //инициализируем модуль RTC
{
  static uint8_t attemptsRTC; //попытки инициализации модуля RTC

  rtc_status = RTC_NOT_FOUND; //модуль RTC не обнаружен

  if (deviceInformation[RTC_ENABLE]) return 2; //выходим

  if (attemptsRTC < 5) attemptsRTC++; //попытка запроса температуры
  else return 2; //иначе выходим

  if (rtcSetConfig()) return 1; //настройка конфигурации чипа
  if (rtcSetSQW()) return 1; //настройка SQW
  if (rtcReadAging()) return 1; //чтение коррекции хода

  rtc_status = RTC_ONLINE; //модуль RTC работает нормально

  return rtcGetTime(RTC_CLEAR_OSF); //запрашиваем время из RTC
}
