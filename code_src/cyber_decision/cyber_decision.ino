#include <M5Unified.h>
#include <math.h>
#include <FastLED.h>
#include <WiFi.h>
#include <WebServer.h>

// --- 传感器与状态机 ---
float accX = 0.0F, accY = 0.0F, accZ = 0.0F;
enum State { IDLE, SHAKING, TOSSING, ROLLING, SHOW_RESULT, WIFI_CONFIG, CUSTOM_DRAW };
State currentState = IDLE;

// --- 硬件参数 ---
const int VIB_PIN = 26;        
const int VIB_INTENSITY = 100; // 震动强度 (0-255)
const int LED_PIN = 32;        
const int NUM_LEDS = 10;       // 如果你的灯珠不是10颗，请在这里修改
CRGB leds[NUM_LEDS];           

unsigned long lastIdleAnimTime = 0;
int idleFrame = 0; 

// --- 默认求签结果池 ---
const char* fortunes[] = {"GREAT", "GOOD", "FAIR", "BAD"};
const char* emojis[] = {"*^O^*", "(^_^)", "(-_-)", "(T_T)"};
const uint16_t emojiColors[] = {TFT_GREEN, TFT_CYAN, TFT_ORANGE, TFT_DARKGREY};
const CRGB ledColors[] = {CRGB::Green, CRGB::Cyan, CRGB::Orange, CRGB::Red};

// --- 自定义名单网络功能区 ---
WebServer server(80); 
String customItems[20]; 
int customItemCount = 0; 
bool isCustomModeReady = false; 

uint32_t getTrueRandom(uint32_t min, uint32_t max) {
  return (esp_random() % (max - min)) + min;
}

// =======================================================
// Web 服务器专属 HTML 页面
// =======================================================
const char* htmlPage = R"rawliteral(
<!DOCTYPE html>
<html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <meta charset="UTF-8">
  <title>Cyber Sync</title>
  <style>
    body { background-color: #0b0c10; color: #66fcf1; font-family: 'Courier New', monospace; text-align: center; padding: 30px; }
    h1 { text-shadow: 0 0 10px #66fcf1; }
    textarea { width: 90%; height: 100px; background: #1f2833; border: 2px solid #45a29e; color: #fff; font-size: 18px; padding: 10px; margin-bottom: 20px;}
    button { background: #45a29e; color: #0b0c10; border: none; padding: 15px 40px; font-size: 20px; font-weight: bold; cursor: pointer; box-shadow: 0 0 15px #45a29e; transition: 0.3s;}
    button:active { transform: scale(0.95); }
  </style>
</head>
<body>
  <h1>CYBER DECISION</h1>
  <p>输入选项 (用英文逗号分隔):</p >
  <textarea id="items">张三,李四,王五,赵六,去吃火锅,去吃烧烤</textarea><br>
  <button onclick="syncData()">SYNC (同步)</button>
  <script>
    function syncData() {
      let data = document.getElementById("items").value;
      fetch('/sync', { method: 'POST', body: data })
        .then(response => {
          alert('同步成功！请摇晃设备开始抽取。');
          document.body.innerHTML = '<h1>SYNC COMPLETE</h1><p>已断开连接，请操作实体设备。</p >';
        });
    }
  </script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", htmlPage);
}

void handleSync() {
  if (server.hasArg("plain")) {
    String data = server.arg("plain");
    customItemCount = 0;
    int start = 0;
    int end = data.indexOf(',');
    while (end != -1 && customItemCount < 20) {
      customItems[customItemCount++] = data.substring(start, end);
      start = end + 1;
      end = data.indexOf(',', start);
    }
    if (start < data.length() && customItemCount < 20) {
      customItems[customItemCount++] = data.substring(start);
    }
    server.send(200, "text/plain", "OK");
    isCustomModeReady = true; 
  }
}

void startWiFiMode() {
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_CYAN);
  M5.Display.setTextDatum(MC_DATUM);
  M5.Display.setTextSize(2);
  M5.Display.drawString("AP: Cyber_Decision", 120, 20);
  
  WiFi.softAP("Cyber_Decision");
  server.on("/", handleRoot);
  server.on("/sync", HTTP_POST, handleSync);
  server.begin();

  M5.Display.qrcode("http://192.168.4.1", 85, 45, 70, 3);
  M5.Display.setTextSize(1.5);
  M5.Display.drawString("Connect WiFi & Scan", 120, 125);
}

void stopWiFiMode() {
  server.stop();
  WiFi.softAPdisconnect(true);
  M5.Display.fillScreen(TFT_BLACK);
  M5.Display.setTextColor(TFT_GREEN);
  M5.Display.setTextSize(2);
  M5.Display.drawString("SYNC COMPLETE!", 120, 67);
  
  ledcWrite(VIB_PIN, VIB_INTENSITY);
  M5.Speaker.tone(2000); delay(100); M5.Speaker.tone(3000); delay(200);
  ledcWrite(VIB_PIN, 0); M5.Speaker.stop();
  delay(1000);
  currentState = IDLE;
}

// =======================================================
// 基础 UI 与动画函数
// =======================================================
void feedbackResult(int type = 0) {
  ledcWrite(VIB_PIN, VIB_INTENSITY); 
  if (type == 1) { M5.Speaker.tone(600); delay(150); M5.Speaker.tone(300); delay(200); } 
  else { M5.Speaker.tone(1500); delay(100); M5.Speaker.tone(2500); delay(150); }
  ledcWrite(VIB_PIN, 0); M5.Speaker.stop(); 
}

void drawHUD() {
  uint16_t hudColor = TFT_CYAN; int len = 20; 
  M5.Display.drawLine(5, 5, 5 + len, 5, hudColor); M5.Display.drawLine(5, 5, 5, 5 + len, hudColor);
  M5.Display.drawLine(235, 5, 235 - len, 5, hudColor); M5.Display.drawLine(235, 5, 235, 5 + len, hudColor);
  M5.Display.drawLine(5, 130, 5 + len, 130, hudColor); M5.Display.drawLine(5, 130, 5, 130 - len, hudColor);
  M5.Display.drawLine(235, 130, 235 - len, 130, hudColor); M5.Display.drawLine(235, 130, 235, 130 - len, hudColor);
}

void updateIdleScreen() {
  if (millis() - lastIdleAnimTime > 1500) {
    lastIdleAnimTime = millis();
    M5.Display.fillScreen(TFT_BLACK);
    drawHUD(); 

    if (isCustomModeReady) {
      M5.Display.setTextColor(TFT_GREEN);
      M5.Display.setTextSize(1.5);
      M5.Display.setTextDatum(TC_DATUM);
      M5.Display.drawString("CUSTOM READY", 120, 10);
    }

    int cx = 120, cy = 67; 
    if (idleFrame == 0) {
      M5.Display.fillCircle(cx, cy - 5, 28, TFT_YELLOW); M5.Display.drawCircle(cx, cy - 5, 23, TFT_ORANGE);
      M5.Display.fillRect(cx - 4, cy - 15, 8, 20, TFT_ORANGE); M5.Display.fillEllipse(cx, cy + 30, 20, 4, TFT_DARKGREY); 
    } else if (idleFrame == 1) {
      M5.Display.fillRoundRect(cx - 22, cy - 22, 44, 44, 8, TFT_WHITE);
      M5.Display.fillCircle(cx, cy, 4, TFT_RED); 
      M5.Display.fillCircle(cx - 10, cy - 10, 3, TFT_BLACK); M5.Display.fillCircle(cx + 10, cy + 10, 3, TFT_BLACK);
      M5.Display.fillCircle(cx - 10, cy + 10, 3, TFT_BLACK); M5.Display.fillCircle(cx + 10, cy - 10, 3, TFT_BLACK);
    } else if (idleFrame == 2) {
      M5.Display.fillRect(cx - 15, cy, 30, 35, TFT_RED); M5.Display.drawLine(cx - 15, cy, cx + 15, cy, TFT_WHITE); 
      M5.Display.fillRoundRect(cx - 8, cy - 25, 4, 30, 1, TFT_YELLOW); M5.Display.fillRoundRect(cx + 5, cy - 15, 4, 20, 1, TFT_YELLOW);
    }
    idleFrame = (idleFrame + 1) % 3; 
  }
}

void playCoinAnimation() {
  M5.Display.fillScreen(TFT_NAVY);
  for (int i = 0; i < 20; i++) {
    int width = abs(40 * cos(i * 0.4)); 
    M5.Display.fillRect(70, 20, 100, 100, TFT_NAVY);
    M5.Display.fillEllipse(120, 70, width, 40, TFT_YELLOW);
    if (width > 10) M5.Display.drawEllipse(120, 70, width-5, 35, TFT_ORANGE);
    
    ledcWrite(VIB_PIN, VIB_INTENSITY); M5.Speaker.tone(2000); 
    delay(30);
    ledcWrite(VIB_PIN, 0); M5.Speaker.stop();
    delay(30);
  }
}

void drawCoinNumber() {
  M5.Display.fillScreen(TFT_BLUE);
  M5.Display.fillCircle(120, 67, 45, TFT_YELLOW); M5.Display.drawCircle(120, 67, 40, TFT_ORANGE);
  M5.Display.setTextColor(TFT_BLACK); M5.Display.setTextSize(6); M5.Display.setTextDatum(MC_DATUM);
  M5.Display.drawString("1", 120, 70);
}

void drawCoinFlower() {
  M5.Display.fillScreen(TFT_BLUE);
  M5.Display.fillCircle(120, 67, 45, TFT_YELLOW); M5.Display.drawCircle(120, 67, 40, TFT_ORANGE);
  uint16_t petalColor = TFT_PINK;
  M5.Display.fillCircle(120, 52, 12, petalColor); M5.Display.fillCircle(120, 82, 12, petalColor);
  M5.Display.fillCircle(105, 67, 12, petalColor); M5.Display.fillCircle(135, 67, 12, petalColor);
  M5.Display.fillCircle(120, 67, 8, TFT_RED);
}

void drawDiceFace(int number, uint16_t bgColor, uint16_t dotColor) {
  int x = 120, y = 67, size = 70, r = 7, offset = 18; 
  M5.Display.fillRoundRect(x - size/2, y - size/2, size, size, 10, bgColor);
  M5.Display.drawRoundRect(x - size/2, y - size/2, size, size, 10, TFT_WHITE); 
  uint16_t centerColor = (number == 1) ? TFT_RED : dotColor;
  if (number == 1 || number == 3 || number == 5) M5.Display.fillCircle(x, y, r + (number==1?3:0), centerColor);
  if (number > 1) { M5.Display.fillCircle(x - offset, y - offset, r, dotColor); M5.Display.fillCircle(x + offset, y + offset, r, dotColor); }
  if (number > 3) { M5.Display.fillCircle(x + offset, y - offset, r, dotColor); M5.Display.fillCircle(x - offset, y + offset, r, dotColor); }
  if (number == 6) { M5.Display.fillCircle(x - offset, y, r, dotColor); M5.Display.fillCircle(x + offset, y, r, dotColor); }
}

void playDiceAnimation() {
  M5.Display.fillScreen(TFT_PURPLE);
  for (int i = 0; i < 15; i++) {
    drawDiceFace(getTrueRandom(1, 7), TFT_LIGHTGREY, TFT_BLACK);
    ledcWrite(VIB_PIN, VIB_INTENSITY); M5.Speaker.tone(1500);
    delay(30);
    ledcWrite(VIB_PIN, 0); M5.Speaker.stop();
    delay(30);
  }
}

void playShakeAnimation() {
  M5.Display.fillScreen(TFT_MAROON);
  for (int i = 0; i < 15; i++) {
    int offset = (i % 2 == 0) ? 18 : -18; 
    M5.Display.fillRect(50, 30, 140, 105, TFT_MAROON);
    M5.Display.fillRoundRect(105 + offset, 45, 6, 40, 2, TFT_YELLOW);
    M5.Display.fillRoundRect(125 + offset, 55, 6, 30, 2, TFT_YELLOW);
    M5.Display.fillRect(95 + offset, 80, 50, 50, TFT_RED);
    M5.Display.drawRect(95 + offset, 80, 50, 50, TFT_WHITE); 
    
    // 灯带随机闪烁
    for(int j = 0; j < NUM_LEDS; j++) leds[j] = CRGB(random(50, 255), random(50, 255), random(50, 255));
    FastLED.show();
    
    ledcWrite(VIB_PIN, VIB_INTENSITY); M5.Speaker.tone(800); 
    delay(35);
    ledcWrite(VIB_PIN, 0); M5.Speaker.stop();
    delay(35);
  }
}

void playCustomShakeAnimation() {
  for (int i = 0; i < 20; i++) {
    M5.Display.fillScreen(TFT_BLACK);
    for(int j = 0; j < NUM_LEDS; j++) leds[j] = CRGB(random(50, 255), random(50, 255), random(50, 255));
    FastLED.show();

    M5.Display.setTextColor(TFT_CYAN);
    M5.Display.setTextDatum(MC_DATUM);
    M5.Display.setTextSize(4);
    M5.Display.drawString(customItems[random(customItemCount)], 120, 67);
    
    ledcWrite(VIB_PIN, VIB_INTENSITY); M5.Speaker.tone(1500); 
    delay(40);
    ledcWrite(VIB_PIN, 0); M5.Speaker.stop();
    delay(40);
  }
}

// =======================================================
// 主循环逻辑
// =======================================================

void setup() {
  auto cfg = M5.config(); 
  M5.begin(cfg); 
  M5.Display.setRotation(3); 
  M5.Speaker.setVolume(255); 
  
  // ESP32 v3.x 核心库的 PWM 初始化方式
  ledcAttach(VIB_PIN, 1000, 8); 
  ledcWrite(VIB_PIN, 0); 
  
  FastLED.addLeds<WS2812, LED_PIN, GRB>(leds, NUM_LEDS);
  FastLED.setBrightness(100); 
  FastLED.clear(); FastLED.show();

  M5.Speaker.stop(); 
  lastIdleAnimTime = millis() - 2000; 
}

void loop() {
  M5.update(); 
  M5.Imu.getAccel(&accX, &accY, &accZ); 
  float acc_mag = sqrt(accX * accX + accY * accY + accZ * accZ);

  // === 待机轮播画面 ===
  if (currentState == IDLE) {
    updateIdleScreen();
  }

  // === 长按 B 键 -> 进入 WiFi 配置模式 ===
  if (M5.BtnB.wasHold() && currentState == IDLE) {
    currentState = WIFI_CONFIG;
    startWiFiMode();
  }
  
  // === 监听网络请求 (仅在 WiFi 模式下) ===
  if (currentState == WIFI_CONFIG) {
    server.handleClient();
    if (isCustomModeReady) {
      stopWiFiMode(); 
    }
    return; // 阻止在连网时触发传感器
  }

  // === 1. 正面 A 键功能区 (短按抛硬币 / 连按3次清除自定义名单) ===
  if (M5.BtnA.wasClicked() && currentState == IDLE) {
    int clicks = M5.BtnA.getClickCount(); 
    
    if (clicks >= 3 && isCustomModeReady) {
      // 连按 3 次清除模式
      isCustomModeReady = false;
      customItemCount = 0;
      
      ledcWrite(VIB_PIN, VIB_INTENSITY);
      M5.Speaker.tone(1000); delay(100);
      M5.Speaker.tone(500); delay(150);
      ledcWrite(VIB_PIN, 0); M5.Speaker.stop();

      M5.Display.fillScreen(TFT_BLACK);
      M5.Display.setTextColor(TFT_ORANGE);
      M5.Display.setTextDatum(MC_DATUM);
      M5.Display.setTextSize(2);
      M5.Display.drawString("MEMORY CLEARED", 120, 67);
      
      currentState = SHOW_RESULT;
      delay(1500);
      currentState = IDLE;
      lastIdleAnimTime = millis() - 2000;
      
    } else {
      // 短按抛硬币
      currentState = TOSSING;
      playCoinAnimation(); 
      if (getTrueRandom(0, 2) == 0) drawCoinNumber(); else drawCoinFlower();
      feedbackResult(0); 
      currentState = SHOW_RESULT;
      delay(2500); 
      currentState = IDLE;
      lastIdleAnimTime = millis() - 2000; 
    }
  }
  
  // === 2. 短按 B 键 -> 掷骰子 ===
  if (M5.BtnB.wasClicked() && currentState == IDLE) {
    currentState = ROLLING;
    playDiceAnimation(); 
    int finalDice = getTrueRandom(1, 7); 
    M5.Display.fillScreen(TFT_PURPLE);
    drawDiceFace(finalDice, TFT_WHITE, TFT_BLACK); 
    feedbackResult(0); 
    currentState = SHOW_RESULT;
    delay(2500); 
    currentState = IDLE;
    lastIdleAnimTime = millis() - 2000;
  }

  // === 3. 摇晃检测 -> 求签 / 自定义抽取 ===
  if (acc_mag > 2.5 && currentState == IDLE) {
    
    if (isCustomModeReady && customItemCount > 0) {
      currentState = CUSTOM_DRAW;
      playCustomShakeAnimation();
      
      int resultIndex = getTrueRandom(0, customItemCount); 
      
      fill_solid(leds, NUM_LEDS, CRGB::Blue); 
      FastLED.show();
      
      M5.Display.fillScreen(TFT_BLUE);
      M5.Display.setTextColor(TFT_WHITE);
      M5.Display.setTextSize(4); 
      M5.Display.setTextDatum(MC_DATUM);
      M5.Display.drawString(customItems[resultIndex], 120, 67);
      
      feedbackResult(0); 
      currentState = SHOW_RESULT;
      delay(3000); 
      
      FastLED.clear(); FastLED.show();
      currentState = IDLE;
      lastIdleAnimTime = millis() - 2000;
      
    } else {
      currentState = SHAKING;
      playShakeAnimation();
      
      int resultIndex = getTrueRandom(0, 4); 
      
      fill_solid(leds, NUM_LEDS, ledColors[resultIndex]); 
      FastLED.show();
      
      M5.Display.fillScreen(TFT_RED);
      M5.Display.setTextColor(emojiColors[resultIndex]);
      M5.Display.setTextSize(5); 
      M5.Display.setTextDatum(MC_DATUM);
      M5.Display.drawString(emojis[resultIndex], 120, 45);
      M5.Display.setTextColor(TFT_YELLOW);
      M5.Display.setTextSize(3);
      M5.Display.drawString(fortunes[resultIndex], 120, 100);
      
      if (resultIndex == 3) {
        feedbackResult(1); 
      } else {
        feedbackResult(0); 
      }
      
      currentState = SHOW_RESULT;
      delay(2500); 
      
      FastLED.clear(); FastLED.show();
      currentState = IDLE;
      lastIdleAnimTime = millis() - 2000;
    }
  }
}