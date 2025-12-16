// uno_test.ino
// 同 firmware_uno_test.ino 内容，命名为与 sketch 文件夹一致，满足 arduino-cli 要求
// UNO 测试固件：用于通过串口文本命令控制数字 IO (DWRITE/DREAD)
// 协议（每行一个命令，\n 结束）：
//   PING         -> 返回 PONG
//   GET_VER      -> 返回 VER:1.0.0
//   DWRITE:PIN:V -> 设置 PIN 为 0 或 1，返回 OK 或 ERR
//   DREAD:PIN    -> 读取 PIN 返回 D{PIN}:0/1

const char* FW_VER = "1.0.0";
String buf = "";
bool readySent = false;
unsigned long readyStartMs = 0;
unsigned long lastReadyMs = 0;

void setup() {
  Serial.begin(115200);
  unsigned long t0 = millis();
  while (!Serial && (millis() - t0 < 2000)) { delay(10); }
  pinMode(13, OUTPUT);
  digitalWrite(13, LOW);

  // Mark start; we'll emit READY repeatedly for a short window so the host
  // can reliably detect device readiness even if the first message is missed.
  readyStartMs = millis();
}

void loop() {
  // Emit READY for up to 5s after boot, at most every 500ms, until we receive a command.
  if (!readySent) {
    unsigned long now = millis();
    if ((now - readyStartMs) < 5000 && (now - lastReadyMs) > 500) {
      Serial.println("READY");
      lastReadyMs = now;
    }
  }

  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      processLine(buf);
      buf = "";
    } else {
      buf += c;
      if (buf.length() > 256) buf = buf.substring(0, 256);
    }
  }
}

void processLine(String s) {
  s.trim();
  if (s.length() == 0) return;

  // Stop READY announcements once host starts talking.
  readySent = true;

  if (s.equalsIgnoreCase("PING")) {
    Serial.println("PONG");
    return;
  }
  if (s.equalsIgnoreCase("GET_VER")) {
    Serial.print("VER:"); Serial.println(FW_VER); return;
  }

  if (s.startsWith("DWRITE:")) {
    int p1 = s.indexOf(':');
    int p2 = s.indexOf(':', p1+1);
    if (p1<0 || p2<0) { Serial.println("ERR"); return; }
    int pin = s.substring(p1+1,p2).toInt();
    int val = s.substring(p2+1).toInt();
    if (pin < 0) { Serial.println("ERR"); return; }
    pinMode(pin, OUTPUT);
    digitalWrite(pin, val ? HIGH : LOW);
    Serial.println("OK");
    return;
  }

  if (s.startsWith("DREAD:")) {
    int p = s.indexOf(':');
    if (p < 0) { Serial.println("ERR"); return; }
    int pin = s.substring(p+1).toInt();
    if (pin < 0) { Serial.println("ERR"); return; }
    pinMode(pin, INPUT);
    int v = digitalRead(pin);
    Serial.print("D"); Serial.print(pin); Serial.print(":"); Serial.println(v);
    return;
  }

  Serial.println("UNKNOWN");
}
