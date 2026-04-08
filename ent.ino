#include <M5StickCPlus.h>
#include <math.h>

// 传感器数据
float accX = 0.0F;
float accY = 0.0F;
float accZ = 0.0F;

// 状态机
enum State { IDLE, SHAKING, TOSSING, ROLLING, SHOW_RESULT };
State currentState = IDLE;

// 待机轮播动画控制变量
unsigned long lastIdleAnimTime = 0;
int idleFrame = 0; // 0: 硬币, 1: 骰子, 2: 签筒

// 结果池
const char* fortunes[] = {"GREAT", "GOOD", "FAIR", "BAD"};
const char* emojis[] = {"*^O^*", "(^_^)", "(-_-)", "(T_T)"};
const uint16_t emojiColors[] = {GREEN, CYAN, ORANGE, DARKGREY};

// 获取真实硬件随机数
uint32_t getTrueRandom(uint32_t min, uint32_t max) {
  return (esp_random() % (max - min)) + min;
}

// --- 绘制赛博朋克 HUD 边框 ---
void drawHUD() {
  uint16_t hudColor = CYAN; // 边框颜色
  int len = 20; // 边角长度
  
  // 左上角
  M5.Lcd.drawLine(5, 5, 5 + len, 5, hudColor);
  M5.Lcd.drawLine(5, 5, 5, 5 + len, hudColor);
  // 右上角
  M5.Lcd.drawLine(235, 5, 235 - len, 5, hudColor);
  M5.Lcd.drawLine(235, 5, 235, 5 + len, hudColor);
  // 左下角
  M5.Lcd.drawLine(5, 130, 5 + len, 130, hudColor);
  M5.Lcd.drawLine(5, 130, 5, 130 - len, hudColor);
  // 右下角
  M5.Lcd.drawLine(235, 130, 235 - len, 130, hudColor);
  M5.Lcd.drawLine(235, 130, 235, 130 - len, hudColor);
}

// --- 动态待机主界面 (去文字，纯视觉轮播) ---
void updateIdleScreen() {
  // 每 1500 毫秒切换一次画面，使用 millis() 不会阻塞主循环检测动作
  if (millis() - lastIdleAnimTime > 1500) {
    lastIdleAnimTime = millis();
    
    M5.Lcd.fillScreen(BLACK);
    drawHUD(); // 绘制高科技边框

    int cx = 120; // 中心 X
    int cy = 67;  // 中心 Y

    if (idleFrame == 0) {
      // 轮播图标 1：跳动的像素硬币
      M5.Lcd.fillCircle(cx, cy - 5, 28, YELLOW);
      M5.Lcd.drawCircle(cx, cy - 5, 23, ORANGE);
      M5.Lcd.fillRect(cx - 4, cy - 15, 8, 20, ORANGE); // 硬币中间的图案纹理
      M5.Lcd.fillEllipse(cx, cy + 30, 20, 4, DARKGREY); // 底部阴影
    } 
    else if (idleFrame == 1) {
      // 轮播图标 2：静静等待的骰子
      M5.Lcd.fillRoundRect(cx - 22, cy - 22, 44, 44, 8, WHITE);
      // 画 5 个点
      M5.Lcd.fillCircle(cx, cy, 4, RED); // 红心
      M5.Lcd.fillCircle(cx - 10, cy - 10, 3, BLACK);
      M5.Lcd.fillCircle(cx + 10, cy + 10, 3, BLACK);
      M5.Lcd.fillCircle(cx - 10, cy + 10, 3, BLACK);
      M5.Lcd.fillCircle(cx + 10, cy - 10, 3, BLACK);
    } 
    else if (idleFrame == 2) {
      // 轮播图标 3：神秘的签筒
      M5.Lcd.fillRect(cx - 15, cy, 30, 35, RED); // 红色筒身
      M5.Lcd.drawLine(cx - 15, cy, cx + 15, cy, WHITE); // 筒口
      // 露出来的签
      M5.Lcd.fillRoundRect(cx - 8, cy - 25, 4, 30, 1, YELLOW);
      M5.Lcd.fillRoundRect(cx + 5, cy - 15, 4, 20, 1, YELLOW);
    }

    // 帧数循环 0 -> 1 -> 2 -> 0
    idleFrame = (idleFrame + 1) % 3; 
  }
}

// =======================================================
// 下面的动画和绘图函数与之前保持一致
// =======================================================

void playCoinAnimation() {
  M5.Lcd.fillScreen(NAVY);
  for (int i = 0; i < 20; i++) {
    int width = abs(40 * cos(i * 0.4)); 
    M5.Lcd.fillRect(70, 20, 100, 100, NAVY);
    M5.Lcd.fillEllipse(120, 70, width, 40, YELLOW);
    if (width > 10) M5.Lcd.drawEllipse(120, 70, width-5, 35, ORANGE);
    delay(40);
  }
}

void drawCoinNumber() {
  M5.Lcd.fillScreen(BLUE);
  M5.Lcd.fillCircle(120, 67, 45, YELLOW);
  M5.Lcd.drawCircle(120, 67, 40, ORANGE);
  M5.Lcd.setTextColor(BLACK);
  M5.Lcd.setTextSize(6);
  M5.Lcd.setTextDatum(MC_DATUM);
  M5.Lcd.drawString("1", 120, 70);
}

void drawCoinFlower() {
  M5.Lcd.fillScreen(BLUE);
  M5.Lcd.fillCircle(120, 67, 45, YELLOW);
  M5.Lcd.drawCircle(120, 67, 40, ORANGE);
  uint16_t petalColor = PINK;
  M5.Lcd.fillCircle(120, 52, 12, petalColor);
  M5.Lcd.fillCircle(120, 82, 12, petalColor);
  M5.Lcd.fillCircle(105, 67, 12, petalColor);
  M5.Lcd.fillCircle(135, 67, 12, petalColor);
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

void playDiceAnimation() {
  M5.Lcd.fillScreen(PURPLE);
  for (int i = 0; i < 15; i++) {
    drawDiceFace(getTrueRandom(1, 7), LIGHTGREY, BLACK);
    delay(50);
  }
}

void playShakeAnimation() {
  M5.Lcd.fillScreen(MAROON);
  for (int i = 0; i < 15; i++) {
    int offset = (i % 2 == 0) ? 18 : -18; 
    M5.Lcd.fillRect(50, 30, 140, 105, MAROON);
    M5.Lcd.fillRoundRect(105 + offset, 45, 6, 40, 2, YELLOW);
    M5.Lcd.fillRoundRect(125 + offset, 55, 6, 30, 2, YELLOW);
    M5.Lcd.fillRect(95 + offset, 80, 50, 50, RED);
    M5.Lcd.drawRect(95 + offset, 80, 50, 50, WHITE); 
    delay(60);
  }
}

// =======================================================
// 主循环逻辑
// =======================================================

void setup() {
  M5.begin();
  M5.Imu.Init();
  M5.Lcd.setRotation(3); 
  // 强制第一次进入 loop() 时立刻绘制一帧待机界面
  lastIdleAnimTime = millis() - 2000; 
}

void loop() {
  M5.update(); 
  M5.Imu.getAccelData(&accX, &accY, &accZ);
  float acc_mag = sqrt(accX * accX + accY * accY + accZ * accZ);

  // === 1. 待机状态：运行轮播动画 ===
  if (currentState == IDLE) {
    updateIdleScreen();
  }

  // === 2. 按键 A -> 抛硬币 ===
  if (M5.BtnA.wasPressed() && currentState == IDLE) {
    currentState = TOSSING;
    playCoinAnimation(); 
    if (getTrueRandom(0, 2) == 0) drawCoinNumber(); else drawCoinFlower();
    currentState = SHOW_RESULT;
    delay(2500); 
    currentState = IDLE;
    lastIdleAnimTime = millis() - 2000; // 退出时强制立刻重绘待机界面
  }
  
  // === 3. 按键 B -> 掷骰子 ===
  else if (M5.BtnB.wasPressed() && currentState == IDLE) {
    currentState = ROLLING;
    playDiceAnimation(); 
    int finalDice = getTrueRandom(1, 7); 
    M5.Lcd.fillScreen(PURPLE);
    drawDiceFace(finalDice, WHITE, BLACK); 
    currentState = SHOW_RESULT;
    delay(2500); 
    currentState = IDLE;
    lastIdleAnimTime = millis() - 2000;
  }

  // === 4. 传感器检测 -> 摇晃求签 ===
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
    currentState = SHOW_RESULT;
    delay(2500); 
    currentState = IDLE;
    lastIdleAnimTime = millis() - 2000;
  }
  
  // 主循环保持极速运转，移除无用的延时以保证灵敏度
}