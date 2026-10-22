#define RTC_ADDR 0x68 //адрес RTC DS3231

#define RTC_CHECK_OSF 0x00 //проверить флаг OSF
#define RTC_CLEAR_OSF 0x01 //проверить и очистить флаг OSF

#define RTC_TIME_REG 0x00 //регистр времени
#define RTC_CONTROL_REG 0x0E //регистр управления
#define RTC_STATUS_REG 0x0F //регистр состояния
#define RTC_AGING_REG 0x10 //регистр старения
#define RTC_TEMP_REG 0x11 //регистр температуры

//структура времени
struct time {
  uint8_t s = 0; //секунды
  uint8_t m = 0; //минуты
  uint8_t h = 8; //часы
  uint8_t DD = 1; //день
  uint8_t MM = 1; //месяц
  uint16_t YY = 2000; //год
  uint8_t DW = 6; //день недели
} RTC;

const uint8_t daysInMonth[] PROGMEM = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31}; //дней в месяце

//-----------------------------------Прерывание от RTC------------------------------------
#if SQW_PORT_ENABLE
ISR(SQW_INT) //внешнее прерывание на пине INT0 - считаем секунды с RTC
{
  tick_sec++; //прибавляем секунду
}
#endif
//-----------------------------Получить 12-ти часовой формат------------------------------
uint8_t get_12h(uint8_t timeH) //получить 12-ти часовой формат
{
  return (timeH > 12) ? (timeH - 12) : (timeH) ? timeH : 12; //возвращаем результат
}
//---------------------------------Получить день недели-----------------------------------
uint8_t getWeekDay(uint16_t YY, uint8_t MM, uint8_t DD) //получить день недели
{
  if (YY >= 2000) YY -= 2000; //если год больше 2000
  uint16_t days = DD; //записываем дату
  for (uint8_t i = 1; i < MM; i++) days += pgm_read_byte(&daysInMonth[i - 1]); //записываем сколько дней прошло до текущего месяца
  if ((MM > 2) && !(YY % 4)) days++; //если високосный год, прибавляем день
  return (days + 365 * YY + (YY + 3) / 4 - 2 + 6) % 7 + 1; //возвращаем день недели
}
//------------------------------Максимальное количество дней------------------------------
uint8_t maxDays(void) //максимальное количество дней
{
  return (((RTC.MM == 2) && !(RTC.YY % 4)) ? 1 : 0) + pgm_read_byte(&daysInMonth[RTC.MM - 1]); //возвращаем количество дней в месяце
}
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
//-------------------------------Чтение коррекции хода-------------------------------------
boolean rtcReadAging(int8_t* data) //чтение коррекции хода
{
  if (wireRequestFrom(RTC_ADDR, RTC_AGING_REG)) return 0; //запрашиваем чтение данных, если нет ответа выходим
  *data = wireReadEndByte(); //записываем результат
  return 1; //выходим
}
//-------------------------------Запись коррекции хода-------------------------------------
void rtcWriteAging(int8_t data) //запись коррекции хода
{
  if (wireBeginTransmission(RTC_ADDR)) return; //начало передачи
  wireWriteByte(RTC_AGING_REG); //устанавливаем адрес записи
  wireWriteByte(data); //записываем коррекцию хода
  wireEndTransmission(); //остановка шины wire
}
//--------------------------------Проверка флага OSF--------------------------------------
boolean rtcGetOSF(boolean mode) //проверка флага OSF
{
  if (wireRequestFrom(RTC_ADDR, RTC_STATUS_REG)) { //запрашиваем чтение данных, если нет ответа то
    SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
    return 1; //выходим
  }
  uint8_t statReg = wireReadEndByte(); //прочитали регистр статуса

  if ((statReg & 0xF0) == 0x80) { //проверяем установлен ли флаг OSF
    if (mode) { //если нужно очистить флаг OSF
      if (wireBeginTransmission(RTC_ADDR)) SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
      else { //иначе отправляем данные
        wireWriteByte(RTC_STATUS_REG); //устанавливаем адрес записи
        wireWriteByte(statReg & 0x7F); //очищаем флаг OSF и отправляем настройку
        wireEndTransmission(); //конец передачи
      }
    }
    SET_ERROR(ERROR_OSF_RTC); //установили ошибку осцилятора модуля RTC
    return 1; //выходим
  }
  return 0; //выходим
}
//-----------------------------------Настройка SQW-----------------------------------------
boolean rtcSetSQW(void) //настройка SQW
{
  if (wireRequestFrom(RTC_ADDR, RTC_CONTROL_REG)) { //запрашиваем чтение данных, если нет ответа то
    SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
    return 0; //выходим
  }
  uint8_t ctrlReg = wireReadEndByte() & 0xE3; //выключаем INTCON и устанавливаем частоту 1Гц

  if (wireBeginTransmission(RTC_ADDR)) SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
  else { //иначе отправляем данные
    wireWriteByte(RTC_CONTROL_REG); //устанавливаем адрес записи
    wireWriteByte(ctrlReg); //отправляем настройку SQW
    wireEndTransmission(); //конец передачи
    return 1; //выходим
  }
  return 0; //выходим
}
//----------------------------Настройка конфигурации чипа---------------------------------
boolean rtcSetConfig(void) //настройка конфигурации чипа
{
  if (wireRequestFrom(RTC_ADDR, RTC_CONTROL_REG)) { //запрашиваем чтение данных, если нет ответа то
    SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
    return 0; //выходим
  }
  uint8_t ctrlReg = wireReadByte() & 0x3C; //отключаем EOSC и BBSQW
  uint8_t statReg = wireReadEndByte() & 0x84; //отключаем 32K

  if (wireBeginTransmission(RTC_ADDR)) SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
  else { //иначе отправляем данные
    wireWriteByte(RTC_CONTROL_REG); //устанавливаем адрес записи
    wireWriteByte(ctrlReg); //отправляем настройку control регистра
    wireWriteByte(statReg); //отправляем настройку status регистра
    wireEndTransmission(); //конец передачи
    return 1; //выходим
  }
  return 0; //выходим
}
//-------------------------------Чтение температуры-------------------------------------
boolean rtcReadTemp(void) //чтение температуры
{
  if (wireRequestFrom(RTC_ADDR, RTC_TEMP_REG)) return 0; //запрашиваем чтение данных, если нет ответа выходим
  uint16_t temp = (((uint16_t)wireReadByte() << 2 | wireReadEndByte() >> 6) * 10) >> 2;
  sens.temp = (temp > 850) ? 0 : temp;
  sens.press = 0; //сбросили давление
  sens.hum = 0; //сбросили влажность
  return 1; //выходим
}
//--------------------------------------Отправить время в RTC------------------------------------------
void rtcSendTime(void) //отправить время в RTC
{
  RTC.DW = getWeekDay(RTC.YY, RTC.MM, RTC.DD); //получаем день недели
  if (wireBeginTransmission(RTC_ADDR)) SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
  else { //иначе отправляем данные
    wireWriteByte(RTC_TIME_REG); //устанавливаем адрес записи
    wireWriteByte(packREG(RTC.s)); //отправляем секунды
    wireWriteByte(packREG(RTC.m)); //отправляем минуты
    wireWriteByte(packREG(RTC.h)); //отправляем часы
    wireWriteByte(0); //пропускаем день недели
    wireWriteByte(packREG(RTC.DD)); //отправляем дату
    wireWriteByte(packREG(RTC.MM)); //отправляем месяц
    wireWriteByte(packREG(RTC.YY - 2000)); //отправляем год
    wireEndTransmission(); //конец передачи
  }
}
//--------------------------------------Запрашиваем время из RTC------------------------------------------
boolean rtcGetTime(boolean mode) //запрашиваем время из RTC
{
  if (!rtcGetOSF(mode)) { //проверка флага OSF
    if (wireRequestFrom(RTC_ADDR, RTC_TIME_REG)) { //запрашиваем чтение данных, если нет ответа выходим
      SET_ERROR(ERROR_WIRE_RTC); //устанавливаем ошибку модуля RTC
      return 0; //выходим
    }
    RTC.s = unpackREG(wireReadByte()); //получаем секунды
    RTC.m = unpackREG(wireReadByte()); //получаем минуты
    RTC.h = unpackREG(wireReadByte()); //получаем часы
    wireReadByte(); //пропускаем день недели
    RTC.DD = unpackREG(wireReadByte()); //получаем дату
    RTC.MM = unpackREG(wireReadByte()); //получаем месяц
    RTC.YY = unpackREG(wireReadEndByte()) + 2000; //получаем год
    RTC.DW = getWeekDay(RTC.YY, RTC.MM, RTC.DD); //получаем день недели
    return 1; //выходим
  }
  return 0; //выходим
}
