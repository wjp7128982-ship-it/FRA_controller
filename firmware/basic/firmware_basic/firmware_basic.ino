// firmware_basic.ino
// “真正可用”的基础控制固件（本轮先支持 Arduino UNO + MEGA2560）
// 串口：115200
// 协议：文本行（以 '\n' 结尾），大小写不敏感
//
// 启动就绪：
//   启动后 5 秒内每 500ms 输出一次 READY；一旦收到任意命令立即停止 READY 广播。
//
// 握手：
//   PING                -> PONG
//   GET_VER             -> VER:2.0.0
//
// IO：
//   WRITE:<PIN>:<0/1>   -> OK | ERR
//   READ:<PIN>          -> <PIN>:<value>
//     - READ:D13  -> D13:0/1
//     - READ:A0   -> A0:0..1023
//
// PWM：
//   PWM:<PIN>:<0..255>  -> OK | ERR
//
// 舵机（最多 6 路）：
//   S<id>:<PIN>:<0..180> -> OK | ERR
//     - id: 1..6
//     - 例：S1:D9:90
//
// 定时器占用说明（MEGA2560）：
//   - 为避免与电机速度脚 44/45/46（Timer5 PWM）冲突，本固件在 MEGA2560 上不使用 Servo 库。
//   - MEGA2560 舵机改为使用 Timer4 生成 50Hz 脉冲：这会影响 Timer4 对应 PWM 引脚 6/7/8 的 analogWrite。
//   - 你的电机速度脚：44/45/46（Timer5）+ 3（Timer3），不受 Timer4 占用影响。
//
// 兼容旧协议（早期 demo）：
//   DWRITE:<PINNUM>:<0/1>
//   DREAD:<PINNUM>

#include <Arduino.h>
#include <ctype.h>
#include <stdlib.h>
#include <string.h>

#if defined(ARDUINO_AVR_MEGA2560) || defined(ARDUINO_AVR_MEGA)
  #include <avr/interrupt.h>
  #include <avr/io.h>
#else
  #include <Servo.h>
#endif

static const char* FW_VER = "2.0.0";

static const uint32_t READY_WINDOW_MS = 5000;
static const uint32_t READY_PERIOD_MS = 500;

static bool readyBroadcastEnabled = true;
static uint32_t bootMs = 0;
static uint32_t lastReadyMs = 0;

static const uint8_t MAX_LINE = 120;
static char lineBuf[MAX_LINE + 1];
static uint8_t lineLen = 0;

#if defined(ARDUINO_AVR_MEGA2560) || defined(ARDUINO_AVR_MEGA)
// MEGA2560：使用 Timer4 生成舵机脉冲（50Hz），避免占用 Timer5（44/45/46 PWM）
static volatile int8_t servoPins[6] = { -1, -1, -1, -1, -1, -1 };
static volatile uint16_t servoPulseUs[6] = { 1500, 1500, 1500, 1500, 1500, 1500 }; // 500..2500

static volatile uint8_t servoIdx = 0;
static volatile uint8_t servoPhase = 0; // 0: start pulse, 1: end pulse, 2: frame gap complete
static volatile uint16_t servoFrameUsedUs = 0;
static volatile int8_t servoActivePin = -1;

static bool anyServoAttached() {
  for (int i = 0; i < 6; i++) {
    if (servoPins[i] >= 0) return true;
  }
  return false;
}

static void detachAllServos() {
  cli();
  for (int i = 0; i < 6; i++) {
    int8_t p = servoPins[i];
    servoPins[i] = -1;
    servoPulseUs[i] = 1500;
    if (p >= 0) {
      pinMode((uint8_t)p, OUTPUT);
      digitalWrite((uint8_t)p, LOW);
    }
  }
  sei();
}

static inline void timer4ScheduleUs(uint16_t us) {
  // prescaler=8 => 0.5us/tick
  uint16_t ticks = (uint16_t)(us * 2);
  OCR4A = (uint16_t)(TCNT4 + ticks);
}

ISR(TIMER4_COMPA_vect) {
start_step:
  if (servoPhase == 2) {
    servoPhase = 0;
    servoIdx = 0;
    servoFrameUsedUs = 0;
  }

  if (servoPhase == 0) {
    // 找到下一个有效舵机
    while (servoIdx < 6 && servoPins[servoIdx] < 0) servoIdx++;

    if (servoIdx >= 6) {
      // 本帧结束，补足到 20ms
      uint16_t rem = (servoFrameUsedUs < 20000) ? (uint16_t)(20000 - servoFrameUsedUs) : 2000;
      servoPhase = 2;
      timer4ScheduleUs(rem);
      return;
    }

    int8_t p = servoPins[servoIdx];
    if (p >= 0) {
      servoActivePin = p;
      digitalWrite((uint8_t)p, HIGH);
    } else {
      servoActivePin = -1;
    }

    uint16_t pulse = servoPulseUs[servoIdx];
    if (pulse < 500) pulse = 500;
    if (pulse > 2500) pulse = 2500;
    servoFrameUsedUs = (uint16_t)(servoFrameUsedUs + pulse);
    servoPhase = 1;
    timer4ScheduleUs(pulse);
    return;
  }

  // servoPhase == 1: 结束当前高电平
  if (servoActivePin >= 0) {
    digitalWrite((uint8_t)servoActivePin, LOW);
  }
  servoActivePin = -1;
  servoIdx++;
  // 脉冲间隔 50us
  servoFrameUsedUs = (uint16_t)(servoFrameUsedUs + 50);
  servoPhase = 0;
  timer4ScheduleUs(50);
  return;
}

static void initTimer4ServoDriver() {
  cli();
  // CTC 模式（WGM42=1），OCR4A 比较
  TCCR4A = 0;
  TCCR4B = 0;
  TCCR4B |= (1 << WGM42);
  // prescaler=8
  TCCR4B |= (1 << CS41);
  TCNT4 = 0;
  servoIdx = 0;
  servoPhase = 2; // 立即进入新帧
  servoFrameUsedUs = 0;
  servoActivePin = -1;
  // 先安排一个很短的比较，尽快启动
  OCR4A = (uint16_t)(TCNT4 + 200);
  // 使能比较中断
  TIMSK4 |= (1 << OCIE4A);
  sei();
}

static int angleToPulseUs(int angle) {
  if (angle < 0) angle = 0;
  if (angle > 180) angle = 180;
  // 500..2500us
  return 500 + (int)((long)angle * 2000L / 180L);
}
#else
static Servo servos[6];
static int servoAttachedPin[6] = { -1, -1, -1, -1, -1, -1 };

static bool anyServoAttached() {
  for (int i = 0; i < 6; i++) {
    if (servos[i].attached()) return true;
  }
  return false;
}

static void detachAllServos() {
  for (int i = 0; i < 6; i++) {
    if (servos[i].attached()) servos[i].detach();
    servoAttachedPin[i] = -1;
  }
}
#endif

// =====================
// Motor (MEGA2560)
// =====================
// 前端协议（SIMPLE 组）：
//   M1:CW:123  /  M1:CCW:123  （0..255）
//   停止通常是速度=0（例如 M1:CW:0）
//
// 你的硬件定义（MEGA2560 专用）：
//   M1 dir=22 pwm=46
//   M2 dir=23 pwm=45
//   M3 dir=25 pwm=3
//   M4 dir=24 pwm=44
//
// 驱动规则（按常见“方向+PWM”理解）：
//   停止：dir LOW; pwm 0
//   正转：dir LOW; pwm = PWM值
//   反转：dir HIGH; pwm = PWM值
//
// 注：若你确实希望“反转时 pwm=0”（你消息里写的是 0），告诉我我再改回去。

// 固定映射仅适用于 MEGA2560（UNO 上访问 22/44/45/46 会有风险）
#if defined(ARDUINO_AVR_MEGA2560) || defined(ARDUINO_AVR_MEGA)
struct MotorPins {
  uint8_t dirPin;
  uint8_t pwmPin;
};

static const MotorPins kMotorPins[4] = {
  {22, 46},
  {23, 45},
  {25, 3},
  {24, 44},
};

static void motorApply(int idx, bool ccw, int pwm) {
  if (idx < 0 || idx > 3) return;
  if (pwm < 0) pwm = 0;
  if (pwm > 255) pwm = 255;

  const MotorPins mp = kMotorPins[idx];

  // 停止优先
  if (pwm == 0) {
    digitalWrite(mp.dirPin, LOW);
    analogWrite(mp.pwmPin, 0);
    return;
  }

  digitalWrite(mp.dirPin, ccw ? HIGH : LOW);
  analogWrite(mp.pwmPin, pwm);
}
#endif

static bool parseMotorPinModeCommand(char* line, char* errOut) {
  // 支持：M1:PIN:<speedPin>:<dirPin>:<val> （E1... 作为别名）
  // 语义：
  //   - speedPin：速度 PWM 引脚（analogWrite）
  //   - dirPin：方向 IO 引脚（digitalWrite）
  //   - val：-255..255，val<0 表示反转；abs(val) 表示速度
  if (!line) return false;
  if (!((line[0] == 'M' || line[0] == 'm' || line[0] == 'E' || line[0] == 'e') && isdigit(line[1]) && line[2] == ':')) return false;

  // token1 should be PIN
  char* p = strchr(line, ':');
  if (!p) return false;
  char* modeTok = p + 1;
  char* p2 = strchr(modeTok, ':');
  if (!p2) return false;
  *p2 = '\0';
  if (!equalsIgnoreCase(modeTok, "PIN")) {
    *p2 = ':'; // restore (best-effort)
    return false;
  }

  int id = line[1] - '0';
  if (id < 1 || id > 4) { if (errOut) strcpy(errOut, "ID"); return true; }

  char* pinATok = p2 + 1;
  char* p3 = strchr(pinATok, ':');
  if (!p3) { if (errOut) strcpy(errOut, "FMT"); return true; }
  *p3 = '\0';
  char* pinBTok = p3 + 1;
  char* p4 = strchr(pinBTok, ':');
  if (!p4) { if (errOut) strcpy(errOut, "FMT"); return true; }
  *p4 = '\0';
  char* valTok = p4 + 1;
  if (valTok[0] == '\0') { if (errOut) strcpy(errOut, "FMT"); return true; }

  int speedPin = -1;
  int dirPin = -1;
  bool isAnalogSpeed = false;
  bool isAnalogDir = false;
  if (!parsePinToken(pinATok, &speedPin, &isAnalogSpeed) || isAnalogSpeed) { if (errOut) strcpy(errOut, "PIN"); return true; }
  if (!parsePinToken(pinBTok, &dirPin, &isAnalogDir) || isAnalogDir) { if (errOut) strcpy(errOut, "PIN"); return true; }

  int raw = atoi(valTok); // allow negative
  bool ccw = raw < 0;
  int v = raw < 0 ? -raw : raw;
  if (v < 0) v = 0;
  if (v > 255) v = 255;

  pinMode(speedPin, OUTPUT);
  pinMode(dirPin, OUTPUT);

  // 若速度引脚用了 44/45/46，复位后强制先写 0 以触发 analogWrite 重新初始化该 PWM 口
  if (speedPin == 44 || speedPin == 45 || speedPin == 46) {
    analogWrite(speedPin, 0);
  }

  if (v == 0) {
    // 停止：方向 LOW；速度 0
    digitalWrite(dirPin, LOW);
    analogWrite(speedPin, 0);
  } else if (ccw) {
    // 反转：方向 HIGH；速度 PWM
    digitalWrite(dirPin, HIGH);
    analogWrite(speedPin, v);
  } else {
    // 正转：方向 LOW；速度 PWM
    digitalWrite(dirPin, LOW);
    analogWrite(speedPin, v);
  }
  Serial.println("OK");
  return true;
}

static bool parseMotorSimpleCommand(char* line, char* errOut) {
  // 支持：M1:CW:123 / M1:CCW:123
  // 也接受 E1:* 作为别名（编码模式启用时前端会发 E1...）
  if (!line) return false;
  if (!((line[0] == 'M' || line[0] == 'm' || line[0] == 'E' || line[0] == 'e') && isdigit(line[1]) && line[2] == ':')) return false;

  int id = line[1] - '0';
  if (id < 1 || id > 4) {
    if (errOut) strcpy(errOut, "ID");
    return true; // 命令前缀匹配，但参数错误：已处理
  }

  // token1=DIR token2=PWM
  char* p = strchr(line, ':');
  if (!p) { if (errOut) strcpy(errOut, "FMT"); return true; }
  char* dirTok = p + 1;
  char* p2 = strchr(dirTok, ':');
  if (!p2) { if (errOut) strcpy(errOut, "FMT"); return true; }
  *p2 = '\0';
  char* pwmTok = p2 + 1;
  if (pwmTok[0] == '\0') { if (errOut) strcpy(errOut, "FMT"); return true; }

  // 引脚配置模式由另一个解析器处理
  if (equalsIgnoreCase(dirTok, "PIN")) return false;

  bool ccw = false;
  if (equalsIgnoreCase(dirTok, "CW")) ccw = false;
  else if (equalsIgnoreCase(dirTok, "CCW")) ccw = true;
  else { if (errOut) strcpy(errOut, "DIR"); return true; }

  int pwm = atoi(pwmTok);

#if defined(ARDUINO_AVR_MEGA2560) || defined(ARDUINO_AVR_MEGA)
  motorApply(id - 1, ccw, pwm);
  Serial.println("OK");
  return true;
#else
  (void)ccw;
  (void)pwm;
  if (errOut) strcpy(errOut, "BOARD");
  return true;
#endif
}

static void trimInPlace(char* s) {
  if (!s) return;
  // left trim
  size_t i = 0;
  while (s[i] == ' ' || s[i] == '\t') i++;
  if (i > 0) {
    size_t j = 0;
    while (s[i]) s[j++] = s[i++];
    s[j] = '\0';
  }
  // right trim
  size_t n = strlen(s);
  while (n > 0 && (s[n - 1] == ' ' || s[n - 1] == '\t')) {
    s[n - 1] = '\0';
    n--;
  }
}

static bool equalsIgnoreCase(const char* a, const char* b) {
  if (!a || !b) return false;
  while (*a && *b) {
    char ca = *a;
    char cb = *b;
    if (ca >= 'a' && ca <= 'z') ca = (char)(ca - 'a' + 'A');
    if (cb >= 'a' && cb <= 'z') cb = (char)(cb - 'a' + 'A');
    if (ca != cb) return false;
    a++; b++;
  }
  return *a == 0 && *b == 0;
}

static bool startsWithIgnoreCase(const char* s, const char* prefix) {
  if (!s || !prefix) return false;
  while (*prefix) {
    char cs = *s;
    char cp = *prefix;
    if (cs == 0) return false;
    if (cs >= 'a' && cs <= 'z') cs = (char)(cs - 'a' + 'A');
    if (cp >= 'a' && cp <= 'z') cp = (char)(cp - 'a' + 'A');
    if (cs != cp) return false;
    s++; prefix++;
  }
  return true;
}

// 解析 PIN：支持 D13 / A0 / 13
// 返回 true 表示成功；isAnalog 表示是否为模拟输入（A*）
static bool parsePinToken(const char* token, int* pinOut, bool* isAnalog) {
  if (!token || !pinOut || !isAnalog) return false;
  if (token[0] == '\0') return false;

  if (token[0] == 'D' || token[0] == 'd') {
    long n = atol(token + 1);
    if (n < 0) return false;
    *pinOut = (int)n;
    *isAnalog = false;
    return true;
  }
  if (token[0] == 'A' || token[0] == 'a') {
    long n = atol(token + 1);
    if (n < 0) return false;
    *pinOut = (int)(A0 + (int)n);
    *isAnalog = true;
    return true;
  }

  // numeric
  char* endPtr = nullptr;
  long n = strtol(token, &endPtr, 10);
  if (endPtr == token) return false;
  if (n < 0) return false;
  *pinOut = (int)n;
  *isAnalog = false;
  return true;
}

static void printPinLabel(const char* token) {
  // 原样回显（保持 D13/A0/13 的形式）
  Serial.print(token);
}

static void stopReadyBroadcast() {
  readyBroadcastEnabled = false;
}

static void replyErr(const char* msg) {
  Serial.print("ERR");
  if (msg && msg[0]) {
    Serial.print(":");
    Serial.print(msg);
  }
  Serial.println();
}

static void processLine(char* line) {
  trimInPlace(line);
  if (line[0] == '\0') return;

  stopReadyBroadcast();

  if (equalsIgnoreCase(line, "PING")) {
    Serial.println("PONG");
    return;
  }

  if (equalsIgnoreCase(line, "GET_VER")) {
    Serial.print("VER:");
    Serial.println(FW_VER);
    return;
  }

  // Motor PIN mode: M1:PIN:<speedPin>:<dirPin>:<val> （E1... 作为别名；val<0 表示反转）
  {
    char em[8] = {0};
    if (parseMotorPinModeCommand(line, em)) {
      if (em[0]) replyErr(em);
      return;
    }
  }

  // Motor SIMPLE: M1:CW:123 / M1:CCW:123 （E1... 作为别名）
  {
    char em[8] = {0};
    if (parseMotorSimpleCommand(line, em)) {
      if (em[0]) replyErr(em);
      return;
    }
  }

  // WRITE:<PIN>:<0/1>
  if (startsWithIgnoreCase(line, "WRITE:")) {
    // token1=PIN, token2=VAL
    char* p = strchr(line, ':');
    if (!p) { replyErr("FMT"); return; }
    char* pinTok = p + 1;
    char* p2 = strchr(pinTok, ':');
    if (!p2) { replyErr("FMT"); return; }
    *p2 = '\0';
    char* valTok = p2 + 1;

    int pin = -1;
    bool isAnalog = false;
    if (!parsePinToken(pinTok, &pin, &isAnalog) || isAnalog) {
      replyErr("PIN");
      return;
    }
    int v = atoi(valTok);
    pinMode(pin, OUTPUT);
    digitalWrite(pin, v ? HIGH : LOW);
    Serial.println("OK");
    return;
  }

  // READ:<PIN>
  if (startsWithIgnoreCase(line, "READ:")) {
    char* p = strchr(line, ':');
    if (!p) { replyErr("FMT"); return; }
    const char* pinTok = p + 1;
    if (pinTok[0] == '\0') { replyErr("PIN"); return; }

    int pin = -1;
    bool isAnalog = false;
    if (!parsePinToken(pinTok, &pin, &isAnalog)) {
      replyErr("PIN");
      return;
    }

    if (isAnalog) {
      int v = analogRead(pin);
      printPinLabel(pinTok);
      Serial.print(":");
      Serial.println(v);
      return;
    }

    pinMode(pin, INPUT);
    int v = digitalRead(pin);
    printPinLabel(pinTok);
    Serial.print(":");
    Serial.println(v);
    return;
  }

  // PWM:<PIN>:<0..255>
  if (startsWithIgnoreCase(line, "PWM:")) {
    char* p = strchr(line, ':');
    if (!p) { replyErr("FMT"); return; }
    char* pinTok = p + 1;
    char* p2 = strchr(pinTok, ':');
    if (!p2) { replyErr("FMT"); return; }
    *p2 = '\0';
    char* valTok = p2 + 1;

    int pin = -1;
    bool isAnalog = false;
    if (!parsePinToken(pinTok, &pin, &isAnalog) || isAnalog) {
      replyErr("PIN");
      return;
    }

    int v = atoi(valTok);
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    pinMode(pin, OUTPUT);
    analogWrite(pin, v);
    Serial.println("OK");
    return;
  }

  // S<id>:<PIN>:<0..180>
  if ((line[0] == 'S' || line[0] == 's') && isdigit(line[1])) {
    int id = line[1] - '0';
    if (id < 1 || id > 6) { replyErr("ID"); return; }
    char* p = strchr(line, ':');
    if (!p) { replyErr("FMT"); return; }
    char* pinTok = p + 1;
    char* p2 = strchr(pinTok, ':');
    if (!p2) { replyErr("FMT"); return; }
    *p2 = '\0';
    char* angleTok = p2 + 1;

    int pin = -1;
    bool isAnalog = false;
    if (!parsePinToken(pinTok, &pin, &isAnalog) || isAnalog) {
      replyErr("PIN");
      return;
    }

    int angle = atoi(angleTok);
    if (angle < 0) angle = 0;
    if (angle > 180) angle = 180;

    const int idx = id - 1;
#if defined(ARDUINO_AVR_MEGA2560) || defined(ARDUINO_AVR_MEGA)
    // Timer4 驱动舵机
    cli();
    int8_t prev = servoPins[idx];
    servoPins[idx] = (int8_t)pin;
    servoPulseUs[idx] = (uint16_t)angleToPulseUs(angle);
    sei();
    if (prev >= 0 && prev != (int8_t)pin) {
      pinMode((uint8_t)prev, OUTPUT);
      digitalWrite((uint8_t)prev, LOW);
    }
    pinMode((uint8_t)pin, OUTPUT);
    Serial.println("OK");
    return;
#else
    if (servoAttachedPin[idx] != pin) {
      if (servos[idx].attached()) servos[idx].detach();
      servos[idx].attach(pin);
      servoAttachedPin[idx] = pin;
    }
    servos[idx].write(angle);
    Serial.println("OK");
    return;
#endif
  }

  // 兼容旧协议：DWRITE:<PINNUM>:<0/1>
  if (startsWithIgnoreCase(line, "DWRITE:")) {
    char* p = strchr(line, ':');
    if (!p) { replyErr("FMT"); return; }
    char* pinTok = p + 1;
    char* p2 = strchr(pinTok, ':');
    if (!p2) { replyErr("FMT"); return; }
    *p2 = '\0';
    char* valTok = p2 + 1;

    int pin = atoi(pinTok);
    int v = atoi(valTok);
    if (pin < 0) { replyErr("PIN"); return; }
    pinMode(pin, OUTPUT);
    digitalWrite(pin, v ? HIGH : LOW);
    Serial.println("OK");
    return;
  }

  // 兼容旧协议：DREAD:<PINNUM>
  if (startsWithIgnoreCase(line, "DREAD:")) {
    char* p = strchr(line, ':');
    if (!p) { replyErr("FMT"); return; }
    int pin = atoi(p + 1);
    if (pin < 0) { replyErr("PIN"); return; }
    pinMode(pin, INPUT);
    int v = digitalRead(pin);
    Serial.print("D");
    Serial.print(pin);
    Serial.print(":");
    Serial.println(v);
    return;
  }

  Serial.println("UNKNOWN");
}

void setup() {
  Serial.begin(115200);
  uint32_t start = millis();
  while (!Serial && (millis() - start < 2000)) {
    delay(10);
  }
  bootMs = millis();
  lastReadyMs = 0;

#if defined(ARDUINO_AVR_MEGA2560) || defined(ARDUINO_AVR_MEGA)
  initTimer4ServoDriver();
#endif

  // Motor pins init (MEGA2560)
#if defined(ARDUINO_AVR_MEGA2560) || defined(ARDUINO_AVR_MEGA)
  for (int i = 0; i < 4; i++) {
    pinMode(kMotorPins[i].dirPin, OUTPUT);
    pinMode(kMotorPins[i].pwmPin, OUTPUT);
    digitalWrite(kMotorPins[i].dirPin, LOW);
    analogWrite(kMotorPins[i].pwmPin, 0);
  }
#endif
}

void loop() {
  // READY 广播窗口（不阻塞串口读写）
  if (readyBroadcastEnabled) {
    uint32_t now = millis();
    if (now - bootMs >= READY_WINDOW_MS) {
      readyBroadcastEnabled = false;
    } else if (lastReadyMs == 0 || (now - lastReadyMs >= READY_PERIOD_MS)) {
      Serial.println("READY");
      lastReadyMs = now;
    }
  }

  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\r') continue;

    if (c == '\n') {
      lineBuf[lineLen] = '\0';
      processLine(lineBuf);
      lineLen = 0;
      continue;
    }

    if (lineLen < MAX_LINE) {
      lineBuf[lineLen++] = c;
    }
  }
}
