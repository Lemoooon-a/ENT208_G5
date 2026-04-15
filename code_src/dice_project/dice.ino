#include <M5StickCPlus.h>
#include <math.h>

// 传感器数据
float accX = 0.0F;
float accY = 0.0F;
float accZ = 0.0F;

// 状态机
enum State { IDLE, SHAKING, TOSSING, ROLLING, SHOW_RESULT };
State currentState = IDLE;

// --- 新增：Vibration HAT 震动马达引脚 (G26) ---
const int VIB_PIN = 26; 

// 待机轮播动画控制变量
unsigned long lastIdleAnimTime = 0;
int idleFrame = 0; 

// 结果池
const char* fortunes[] = {"GREAT", "GOOD", "FAIR", "BAD"};
const char* emojis[] = {"*^O^*", "(^_^)", "(-_-)", "(T_T)"};
const uint16_t emojiColors[] = {GREEN, CYAN, ORANGE, DARKGREY};

// 获取真实硬件随机数
uint32_t getTrueRandom(uint32_t min, uint32_t max) {
  return (esp_random() % (max - min)) + min;
}

// 结果揭晓时的“大震动”确认反馈
void vibrateResult() {
  digitalWrite(VIB_PIN, HIGH);
  delay(200); // 持续震动 200ms
  digitalWrite(VIB_PIN, LOW);
}

// --- 绘制赛博朋克 HUD 边框 ---
void drawHUD() {
  uint16_t hudColor = CYAN; 
  int len = 20; 
  M5.Lcd.drawLine(5, 5, 5 + len, 5, hudColor); M5.Lcd.drawLine(5, 5, 5, 5 + len, hudColor);
  M5.Lcd.drawLine(235, 5, 235 - len, 5, hudColor); M5.Lcd.drawLine(235, 5, 235, 5 + len, hudColor);
  M5.Lcd.drawLine(5, 130, 5 + len, 130, hudColor); M5.Lcd.drawLine(5, 130, 5, 130 - len, hudColor);
  M5.Lcd.drawLine(235, 130, 235 - len, 130, hudColor); M5.Lcd.drawLine(235, 130, 235, 130 - len, hudColor);
}

// --- 动态待机主界面 ---
void updateIdleScreen() {
  if (millis() - lastIdleAnimTime > 1500) {
    lastIdleAnimTime = millis();
    M5.Lcd.fillScreen(BLACK);
    drawHUD(); 

    int cx = 120, cy = 67; 
    if (idleFrame == 0) {
      M5.Lcd.fillCircle(cx, cy - 5, 28, YELLOW); M5.Lcd.drawCircle(cx, cy - 5, 23, ORANGE);
      M5.Lcd.fillRect(cx - 4, cy - 15, 8, 20, ORANGE); M5.Lcd.fillEllipse(cx, cy + 30, 20, 4, DARKGREY); 
    } 
    else if (idleFrame == 1) {
      M5.Lcd.fillRoundRect(cx - 22, cy - 22, 44, 44, 8, WHITE);
      M5.Lcd.fillCircle(cx, cy, 4, RED); 
      M5.Lcd.fillCircle(cx - 10, cy - 10, 3, BLACK); M5.Lcd.fillCircle(cx + 10, cy + 10, 3, BLACK);
      M5.Lcd.fillCircle(cx - 10, cy + 10, 3, BLACK); M5.Lcd.fillCircle(cx + 10, cy - 10, 3, BLACK);
    } 
    else if (idleFrame == 2) {
      M5.Lcd.fillRect(cx - 15, cy, 30, 35, RED); M5.Lcd.drawLine(cx - 15, cy, cx + 15, cy, WHITE); 
      M5.Lcd.fillRoundRect(cx - 8, cy - 25, 4, 30, 1, YELLOW); M5.Lcd.fillRoundRect(cx + 5, cy - 15, 4, 20, 1, YELLOW);
    }
    idleFrame = (idleFrame + 1) % 3; 
  }
}

// --- 带高频震动反馈的抛硬币动画 ---
void playCoinAnimation() {
  M5.Lcd.fillScreen(NAVY);
  for (int i = 0; i < 20; i++) {
    int width = abs(40 * cos(i * 0.4)); 
    M5.Lcd.fillRect(70, 20, 100, 100, NAVY);
    M5.Lcd.fillEllipse(120, 70, width, 40, YELLOW);
    if (width > 10) M5.Lcd.drawEllipse(120, 70, width-5, 35, ORANGE);
    
    // 脉冲震动：短促的哒哒声模拟翻转
    digitalWrite(VIB_PIN, HIGH);
    delay(20);
    digitalWrite(VIB_PIN, LOW);
    delay(20);
  }
}

void drawCoinNumber() {
  M5.Lcd.fillScreen(BLUE);
  M5.Lcd.fillCircle(120, 67, 45, YELLOW); M5.Lcd.drawCircle(120, 67, 40, ORANGE);
  M5.Lcd.setTextColor(BLACK); M5.Lcd.setTextSize(6); M5.Lcd.setTextDatum(MC_DATUM);
  M5.Lcd.drawString("1", 120, 70);
}

void drawCoinFlower() {
  M5.Lcd.fillScreen(BLUE);
  M5.Lcd.fillCircle(120, 67, 45, YELLOW); M5.Lcd.drawCircle(120, 67, 40, ORANGE);
  uint16_t petalColor = PINK;
  M5.Lcd.fillCircle(120, 52, 12, petalColor); M5.Lcd.fillCircle(120, 82, 12, petalColor);
  M5.Lcd.fillCircle(105, 67, 12, petalColor); M5.Lcd.fillCircle(135, 67, 12, petalColor);
  M5.Lcd.fillCircle(120, 67, 8, RED);
}

void drawDiceFace(int number, uint16_t bgColor, uint16_t dotColor) {
  int x = 120, y = 67, size = 70, r = 7, offset = 18; 
  M5.Lcd.fillRoundRect(x - size/2, y - size/2, size, size, 10, bgColor);
  M5.Lcd.drawRoundRect(x - size/2, y - size/2, size, size, 10, WHITE); 
  uint16_t centerColor = (number == 1) ? RED : dotColor;
  if (number == 1 || number == 3 || number == 5) M5.Lcd.fillCircle(x, y, r + (number==1?3:0), centerColor);
  if (number > 1) { M5.Lcd.fillCircle(x - offset, y - offset, r, dotColor); M5.Lcd.fillCircle(x + offset, y + offset, r, dotColor); }
  if (number > 3) { M5.Lcd.fillCircle(x + offset, y - offset, r, dotColor); M5.Lcd.fillCircle(x - offset, y + offset, r, dotColor); }
  if (number == 6) { M5.Lcd.fillCircle(x - offset, y, r, dotColor); M5.Lcd.fillCircle(x + offset, y, r, dotColor); }
}

// --- 带撞击震动反馈的骰子动画 ---
void playDiceAnimation() {
  M5.Lcd.fillScreen(PURPLE);
  for (int i = 0; i < 15; i++) {
    drawDiceFace(getTrueRandom(1, 7), LIGHTGREY, BLACK);
    
    // 每次点数变化时短震一次，模拟骰子碰撞桌子
    digitalWrite(VIB_PIN, HIGH);
    delay(20);
    digitalWrite(VIB_PIN, LOW);
    delay(30);
  }
}

// --- 带左右撞击震动反馈的摇签动画 ---
void playShakeAnimation() {
  M5.Lcd.fillScreen(MAROON);
  for (int i = 0; i < 15; i++) {
    int offset = (i % 2 == 0) ? 18 : -18; 
    M5.Lcd.fillRect(50, 30, 140, 105, MAROON);
    M5.Lcd.fillRoundRect(105 + offset, 45, 6, 40, 2, YELLOW);
    M5.Lcd.fillRoundRect(125 + offset, 55, 6, 30, 2, YELLOW);
    M5.Lcd.fillRect(95 + offset, 80, 50, 50, RED);
    M5.Lcd.drawRect(95 + offset, 80, 50, 50, WHITE); 
    
    // 签筒每次晃动方向改变时震动
    digitalWrite(VIB_PIN, HIGH);
    delay(25);
    digitalWrite(VIB_PIN, LOW);
    delay(35);
  }
}

// =======================================================
// 主循环逻辑
// =======================================================

void setup() {
  M5.begin();
  M5.Imu.Init();
  M5.Lcd.setRotation(3); 
  
  // 初始化震动马达引脚
  pinMode(VIB_PIN, OUTPUT);
  digitalWrite(VIB_PIN, LOW); // 确保默认关闭

  lastIdleAnimTime = millis() - 2000; 
}

void loop() {
  M5.update(); 
  M5.Imu.getAccelData(&accX, &accY, &accZ);
  float acc_mag = sqrt(accX * accX + accY * accY + accZ * accZ);

  if (currentState == IDLE) {
    updateIdleScreen();
  }

  // === 1. 按键 A -> 抛硬币 ===
  if (M5.BtnA.wasPressed() && currentState == IDLE) {
    currentState = TOSSING;
    playCoinAnimation(); 
    if (getTrueRandom(0, 2) == 0) drawCoinNumber(); else drawCoinFlower();
    
    vibrateResult(); // 结果揭晓大震动
    
    currentState = SHOW_RESULT;
    delay(2500); 
    currentState = IDLE;
    lastIdleAnimTime = millis() - 2000; 
  }
  
  // === 2. 按键 B -> 掷骰子 ===
  else if (M5.BtnB.wasPressed() && currentState == IDLE) {
    currentState = ROLLING;
    playDiceAnimation(); 
    int finalDice = getTrueRandom(1, 7); 
    M5.Lcd.fillScreen(PURPLE);
    drawDiceFace(finalDice, WHITE, BLACK); 
    
    vibrateResult(); // 结果揭晓大震动
    
    currentState = SHOW_RESULT;
    delay(2500); 
    currentState = IDLE;
    lastIdleAnimTime = millis() - 2000;
  }

  // === 3. 传感器检测 -> 摇晃求签 ===
  else if (acc_mag > 2.5 && currentState == IDLE) {
    currentState = SHAKING;
    playShakeAnimation();
    int resultIndex = getTrueRandom(0, 4); 
    M5.Lcd.fillScreen(RED);
    M5.Lcd.setTextColor(emojiColors[resultIndex]);
    M5.Lcd.setTextSize(5); 
    M5.Lcd.setTextDatum(MC_DATUM);
    M5.Lcd.drawString(emojis[resultIndex], 120, 45);
    M5.Lcd.setTextColor(YELLOW);
    M5.Lcd.setTextSize(3);
    M5.Lcd.drawString(fortunes[resultIndex], 120, 100);
    
    vibrateResult(); // 结果揭晓大震动
    
    currentState = SHOW_RESULT;
    delay(2500); 
    currentState = IDLE;
    lastIdleAnimTime = millis() - 2000;
  }
}