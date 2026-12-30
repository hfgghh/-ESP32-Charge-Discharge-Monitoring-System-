#include <WebServer.h>
#include <INA226.h>
#include <Wire.h>
#include <WiFi.h>

const char* ssid     = "Xiaomi_B81F";
const char* password = "Ppp@123456";

WebServer server(80);
INA226 ina(0x40);

const float Vmax = 16.0;
const float Vmin = 9.0;
const float Imax = 3.0;
const float SHUNT_OHM = 0.1;
const float MAX_CURRENT = 5.0;

#define LED_PIN 2
uint8_t ledBright = 0;
int8_t ledDir = 1;
unsigned long lastLedTime = 0;

bool wifiOk = false;
bool sensorOk = false;

float shuntVoltage = 0;
float busVoltage   = 0;
float current_mA   = 0;
float power_mW     = 0;

// WiFi重连
void wifiCheck(){
  if(WiFi.status() != WL_CONNECTED){
    Serial.println("WiFi掉线，重连");
    WiFi.reconnect();
    delay(400);
    wifiOk = false;
  }else{
    wifiOk = true;
  }
}

// 读取传感器，带容错
bool readSensor(){
  if(!ina.isConnected()){
    Wire.begin(21,22);
    ina.begin();
    ina.setMaxCurrentShunt(MAX_CURRENT, SHUNT_OHM);
    delay(100);
    if(!ina.isConnected()) {
      sensorOk = false;
      return false;
    }
  }
  shuntVoltage = ina.getShuntVoltage_mV();
  busVoltage   = ina.getBusVoltage();
  current_mA   = ina.getCurrent_mA();
  power_mW     = ina.getPower_mW();
  sensorOk = true;
  return true;
}

// LED状态机
void ledTask(){
  unsigned long now = millis();
  if(!wifiOk){
    static unsigned long lastFlash = 0;
    static bool ledState = false;
    if(now - lastFlash >= 100){
      lastFlash = now;
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState);
    }
    return;
  }
  if(!sensorOk){
    static unsigned long lastFlash = 0;
    static bool ledState = false;
    if(now - lastFlash >= 500){
      lastFlash = now;
      ledState = !ledState;
      digitalWrite(LED_PIN, ledState);
    }
    return;
  }
  const unsigned long ledStepMs = 10;
  if (now - lastLedTime >= ledStepMs)
  {
    lastLedTime = now;
    ledBright += ledDir;
    if(ledBright >= 255){
      ledBright = 255;
      ledDir = -1;
    }else if(ledBright <= 0){
      ledBright = 0;
      ledDir = 1;
    }
    analogWrite(LED_PIN, ledBright);
  }
}

// 网页主页面
void handleRoot() {
  String html;
  String target = server.hasArg("t") ? server.arg("t") : "v";
  if(target != "i" && target != "p") target = "v";

  bool ok = readSensor();
  if(!ok){
    html = "<html><meta charset='UTF-8'>";
    html += "<style>body{font-size:24px;padding:20px;}</style>";
    html += "<div style='color:red;font-weight:bold;'>传感器读取失败！</div>";
    html += "</html>";
    server.send(200, "text/html", html);
    return;
  }

  const char *v_c = busVoltage > Vmax || busVoltage < Vmin ? "red" : "#000";
  const char *i_c = current_mA > Imax*1000 ? "red" : "#000";

  html = "<html><meta charset='UTF-8'>";
  html += "<style>body{font-size:24px;padding:20px;}.nav a{margin-right:15px;}.chart-box{width:95%;height:260px;margin-top:15px;}.lib-err{color:red;font-weight:bold;}</style>";
  // 国内 CDN（staticfile）；若仍加载不出，可换下方 bootcdn 备选
  html += "<script src=\"https://cdn.staticfile.net/Chart.js/3.9.1/chart.min.js\"></script>";

  html += "<div class=\"nav\">";
  html += "<a href=\"/?t=v\">电压曲线</a>";
  html += "<a href=\"/?t=i\">电流曲线</a>";
  html += "<a href=\"/?t=p\">功率曲线</a>";
  html += "</div>";

  html += "<div>电压：<span id=\"v\" style='color:"; html += v_c; html += "'>"; html += String(busVoltage,3); html += " V</span></div>";
  html += "<div>电流：<span id=\"i\" style='color:"; html += i_c; html += "'>"; html += String(current_mA,2); html += " mA</span></div>";
  html += "<div>功率：<span id=\"p\">"; html += String(power_mW,2); html += " mW</span></div>";

  html += "<div id=\"liberr\" class=\"lib-err\" style=\"display:none;\">图表库未加载，曲线无法显示（检查浏览器网络/CDN）</div>";
  html += "<div class=\"chart-box\"><canvas id=\"chart\"></canvas></div>";

  html += "<script>";
  html += "const TARGET = \""; html += target; html += "\";";
  html += "const conf = {v:{label:\"电压(V)\",color:\"#e53935\",key:\"voltage\",unit:\"V\"},";
  html += "i:{label:\"电流(mA)\",color:\"#1e88e5\",key:\"current\",unit:\"mA\"},";
  html += "p:{label:\"功率(mW)\",color:\"#43a047\",key:\"power\",unit:\"mW\"}};";
  html += "const c = conf[TARGET];";
  html += "const maxPoint = 3600;const labels=[],dataList=[];let tick=0;";

  html += "if(typeof Chart === 'undefined'){";
  html += "document.getElementById('liberr').style.display='block';";
  html += "}else{";
  html += "const chart=new Chart(document.getElementById('chart'),{";
  html += "type:'line',data:{labels:labels,datasets:[{label:c.label,data:dataList,borderColor:c.color,fill:false,tension:0.2,pointRadius:0}]},";
  html += "options:{responsive:true,maintainAspectRatio:false,scales:{x:{title:{display:true,text:\"时间\"}},y:{title:{display:true,text:c.unit}}}}});";

  html += "async function getData(){try{";
  html += "const r=await fetch('/data');const d=await r.json();";
  html += "if(!d.ok){return;}";
  html += "document.getElementById('v').innerText=d.voltage.toFixed(3)+' V';";
  html += "document.getElementById('i').innerText=d.current.toFixed(2)+' mA';";
  html += "document.getElementById('p').innerText=d.power.toFixed(2)+' mW';";
  html += "tick++;if(tick%10===0){labels.push(new Date().toLocaleTimeString());dataList.push(d[c.key]);";
  html += "if(labels.length>maxPoint){labels.shift();dataList.shift();}chart.update();}}catch(e){console.error(e);}}";

  html += "getData();setInterval(getData,1000);}";
  html += "</script></html>";

  server.send(200, "text/html", html);
}

// JSON数据接口 /data
void handleData()
{
  readSensor();
  String json = "{";
  json += "\"ok\":"; json += sensorOk ? "true" : "false";
  json += ",\"voltage\":"; json += String(busVoltage,3);
  json += ",\"current\":"; json += String(current_mA,2);
  json += ",\"power\":"; json += String(power_mW,2);
  json += "}";
  server.send(200, "application/json", json);
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);
  Wire.begin(21,22);
  ina.begin();
  ina.setMaxCurrentShunt(MAX_CURRENT, SHUNT_OHM);

  WiFi.begin(ssid, password);
  while(WiFi.status() != WL_CONNECTED){
    digitalWrite(LED_PIN, HIGH);
    delay(500);
    Serial.print(".");
  }
  wifiOk = true;
  Serial.println("\nIP："+WiFi.localIP().toString());

  server.on("/", handleRoot);
  server.on("/data", handleData);
  server.begin();
  Serial.println("web启动");
}

void loop() {
  ledTask();
  wifiCheck();
  server.handleClient();
  delay(5);
}
