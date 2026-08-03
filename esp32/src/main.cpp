#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>
#include <ESP32Ping.h>
#include <AsyncTCP.h>
#include <ESPAsyncWebServer.h>
#include <HTTPClient.h>
#include <Update.h>
#include <IRrecv.h>
#include <IRremoteESP8266.h>
#include <IRac.h>
#include <IRtext.h>
#include <IRutils.h>
#include <IRsend.h>
#include <time.h>
#include <esp_task_wdt.h>
#include <FS.h>
#include <SPIFFS.h>
#include <atomic>
#include <mutex>

// Wifi
String SSID = "";
String PASSWORD = "";
const char NTP_SERVER[] = "ntp.jst.mfeed.ad.jp";

// HTTP Server
#define HTTP_PORT 80
AsyncWebServer server(HTTP_PORT);

// OTA
#ifndef OTA_HOSTNAME
#define OTA_HOSTNAME "ESP32-IR"
#endif

#ifndef OTA_PORT
#define OTA_PORT 3232
#endif

#ifndef OTA_PASSWORD
#define OTA_PASSWORD "esp32-ir"
#endif

// IR Config
int recvPin = 18;
int sendPin = 23;
IRsend irsend(sendPin);

bool rebootFlag = false;
std::atomic<bool> httpOtaInProgress{false};
std::atomic<bool> httpOtaPending{false};
String httpOtaUrl = "";
std::mutex httpOtaMutex;

const uint16_t kCaptureBufferSize = 1024;
const uint8_t kTimeout = 200;
const uint16_t kMinUnknownSize = 100;
const uint8_t kTolerancePercentage = kTolerance;
IRrecv irrecv(recvPin, kCaptureBufferSize, kTimeout, true);
decode_results results;

static String requestBody;
static fs::SPIFFSFS StorageFS;
static const char WEB_FS_LABEL[] = "spiffs";
static const char STORAGE_FS_LABEL[] = "storage";
static const char DISABLED_WEB_FS_LABEL[] = "__webfs_disabled__";
static const char WEB_FS_BASE[] = "/spiffs";
static const char STORAGE_FS_BASE[] = "/storage";
static fs::FS *DataFS = &StorageFS;
static bool WebFSOTAEnabled = false;

fs::FS &dataFS()
{
  return *DataFS;
}

void sendJsonError(AsyncWebServerRequest *request, int code, const char *message)
{
  JsonDocument json;
  json["status"] = "error";
  json["message"] = message;
  request->send(code, "application/json", json.as<String>());
}

String getHttpOtaUrl()
{
  std::lock_guard<std::mutex> lock(httpOtaMutex);
  return httpOtaUrl;
}

void setHttpOtaUrl(const String &url)
{
  std::lock_guard<std::mutex> lock(httpOtaMutex);
  httpOtaUrl = url;
}

bool scheduleHttpOTA(const String &url)
{
  std::lock_guard<std::mutex> lock(httpOtaMutex);
  if (httpOtaInProgress.load() || httpOtaPending.load())
  {
    return false;
  }
  httpOtaUrl = url;
  httpOtaPending.store(true);
  return true;
}

bool takeScheduledHttpOTA(String &url)
{
  std::lock_guard<std::mutex> lock(httpOtaMutex);
  if (!httpOtaPending.load() || httpOtaInProgress.load())
  {
    return false;
  }
  url = httpOtaUrl;
  httpOtaPending.store(false);
  httpOtaInProgress.store(true);
  return true;
}

bool isValidOtaPassword(JsonDocument &json)
{
  String password = json["password"].as<String>();
  String otaPassword = json["ota_password"].as<String>();
  return password == OTA_PASSWORD || otaPassword == OTA_PASSWORD;
}

// WiFi AP Mode
void wifiAPMode()
{
  Serial.println("Starting AP mode...");
  WiFi.mode(WIFI_AP);
  WiFi.softAPConfig(IPAddress(192, 168, 0, 1), IPAddress(192, 168, 0, 1), IPAddress(255, 255, 255, 0));
  WiFi.softAP("ESP32-IR", "");
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());
}

// WiFiの初期化
void initWiFi()
{
  // 設定ファイルの読み込み
  File file = dataFS().open("/wifi.json", FILE_READ);
  if (!file)
  {
    Serial.println("Failed to open file for reading");
  }
  JsonDocument json;
  DeserializationError error = deserializeJson(json, file);
  if (error)
  {
    Serial.println("Failed to parse wifi.json");
    file.close();
    wifiAPMode();
    return;
  }
  file.close();

  Serial.println("wifi.json loaded");
  Serial.println("WiFi: " + json.as<String>());

  SSID = json["ssid"].as<String>();
  PASSWORD = json["password"].as<String>();
  if (json["ipaddress"] != "" && json["gateway"] != "" && json["netmask"] != "")
  {
    IPAddress ipaddr, gateway, netmask;
    ipaddr.fromString(json["ipaddress"].as<String>());
    gateway.fromString(json["gateway"].as<String>());
    netmask.fromString(json["netmask"].as<String>());
    WiFi.config(ipaddr, gateway, netmask);
  }
  else
  {
    WiFi.config(INADDR_NONE, INADDR_NONE, INADDR_NONE);
  }

  WiFi.begin(SSID, PASSWORD);
  int count = 0;
  while (WiFi.status() != WL_CONNECTED)
  {
    Serial.print(".");
    count++;
    delay(100);
    if (count > 30)
    {
      Serial.println("Failed to connect to WiFi");
      return;
    }
  }
  IPAddress ipaddr, gateway;
  ipaddr = WiFi.localIP();
  gateway = WiFi.gatewayIP();

  Serial.print("IP Address: ");
  Serial.println(ipaddr);
  Serial.print("Gateway: ");
  Serial.println(gateway);
}

void resetWiFi()
{
  // WiFiの設定を削除
  dataFS().remove("/wifi.json");
  Serial.println("WiFi settings deleted");
}

void initOTA()
{
  if (WiFi.status() != WL_CONNECTED && WiFi.getMode() != WIFI_AP)
  {
    Serial.println("OTA skipped: WiFi is not ready");
    return;
  }

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPort(OTA_PORT);
  ArduinoOTA.setPartitionLabel(WebFSOTAEnabled ? WEB_FS_LABEL : DISABLED_WEB_FS_LABEL);

  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    String type = "firmware";
    if (ArduinoOTA.getCommand() == U_SPIFFS)
    {
      type = "filesystem";
      SPIFFS.end();
    }
    Serial.println("Start OTA update: " + type);
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("\nEnd OTA");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    if (total > 0)
    {
      Serial.printf("OTA Progress: %u%%\r", (progress * 100) / total);
    }
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("OTA Error[%u]: ", error);
    if (error == OTA_AUTH_ERROR)
      Serial.println("Auth Failed");
    else if (error == OTA_BEGIN_ERROR)
      Serial.println("Begin Failed");
    else if (error == OTA_CONNECT_ERROR)
      Serial.println("Connect Failed");
    else if (error == OTA_RECEIVE_ERROR)
      Serial.println("Receive Failed");
    else if (error == OTA_END_ERROR)
      Serial.println("End Failed");
  });
  ArduinoOTA.begin();

  Serial.print("OTA ready: ");
  Serial.print(OTA_HOSTNAME);
  Serial.print(" port ");
  Serial.println(OTA_PORT);
}

bool runHttpOTA(const String &url)
{
  httpOtaInProgress.store(true);
  Serial.println("Starting HTTP OTA from: " + url);

  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setConnectTimeout(10000);
  http.setTimeout(30000);

  if (!http.begin(url))
  {
    Serial.println("HTTP OTA failed: invalid URL");
    httpOtaInProgress.store(false);
    return false;
  }

  int responseCode = http.GET();
  if (responseCode != HTTP_CODE_OK)
  {
    Serial.printf("HTTP OTA GET failed: %d\n", responseCode);
    http.end();
    httpOtaInProgress.store(false);
    return false;
  }

  int contentLength = http.getSize();
  if (contentLength <= 0)
  {
    Serial.println("HTTP OTA failed: missing content length");
    http.end();
    httpOtaInProgress.store(false);
    return false;
  }

  if (!Update.begin(contentLength))
  {
    Serial.printf("HTTP OTA failed: not enough space (%d bytes)\n", contentLength);
    http.end();
    httpOtaInProgress.store(false);
    return false;
  }

  WiFiClient *stream = http.getStreamPtr();
  const size_t bufferSize = 1024;
  uint8_t buffer[bufferSize];
  size_t totalWritten = 0;
  int lastProgress = -1;

  while (http.connected() && totalWritten < (size_t)contentLength)
  {
    size_t available = stream->available();
    if (available > 0)
    {
      size_t toRead = min(available, bufferSize);
      int bytesRead = stream->readBytes(buffer, toRead);
      if (bytesRead <= 0)
      {
        delay(1);
        continue;
      }

      size_t written = Update.write(buffer, bytesRead);
      if (written != (size_t)bytesRead)
      {
        Serial.printf("HTTP OTA write failed: %u/%d\n", written, bytesRead);
        Update.abort();
        http.end();
        httpOtaInProgress.store(false);
        return false;
      }

      totalWritten += written;
      int progress = (totalWritten * 100) / contentLength;
      if (progress != lastProgress && progress % 10 == 0)
      {
        Serial.printf("HTTP OTA Progress: %d%%\n", progress);
        lastProgress = progress;
      }
    }

    ArduinoOTA.handle();
    esp_task_wdt_reset();
    delay(1);
  }

  bool success = totalWritten == (size_t)contentLength && Update.end();
  if (success)
  {
    Serial.println("HTTP OTA update finished successfully");
    rebootFlag = true;
  }
  else
  {
    Serial.printf("HTTP OTA failed: %s\n", Update.errorString());
    Update.abort();
  }

  http.end();
  httpOtaInProgress.store(false);
  return success;
}

int checkID(AsyncWebServerRequest *request)
{
  int id = request->pathArg(0).toInt();
  Serial.print("id: ");
  Serial.println(id);

  if (id < 1 || id > 255)
  {
    JsonDocument json;
    json["status"] = "error";
    json["message"] = "Invalid id";
    request->send(400, "application/json", json.as<String>());
    return -1;
  }
  return id;
}

// HTTP Handler
void getIRrecive(AsyncWebServerRequest *request)
{
  // IDのチェック
  int id = checkID(request);
  if (id == -1)
  {
    return;
  }

  JsonDocument json;
  unsigned long startMillis = millis(); // 現在の時間を取得
  unsigned long waitTime = 10000;       // 10秒待つ

  bool received = false;

  // 10秒間、irrecv.decodeを試みる
  while (millis() - startMillis < waitTime)
  {
    if (irrecv.decode(&results))
    {
      received = true;
      break;
    }
    delay(10);
    esp_task_wdt_reset();
  }
  if (received)
  {
    for (uint16_t i = 1; i < results.rawlen; i++)
    {
      uint32_t usecs;
      for (usecs = results.rawbuf[i] * kRawTick; usecs > UINT16_MAX; usecs -= UINT16_MAX)
      {
      }
      json["rawData"].add(usecs);
    }
  }
  else
  {
    json["status"] = "error";
    json["message"] = "IR receive timeout";
    request->send(500, "application/json", json.as<String>());
    return;
  }

  String fileName = "/irRawData_" + String(id) + ".json";
  String name = "";
  File existingFile = dataFS().open(fileName, FILE_READ);
  if (existingFile)
  {
    JsonDocument existingJson;
    DeserializationError error = deserializeJson(existingJson, existingFile);
    if (!error && !existingJson["name"].isNull())
    {
      name = existingJson["name"].as<String>();
    }
    existingFile.close();
  }

  json["id"] = id;
  json["name"] = name;
  File file = dataFS().open(fileName, FILE_WRITE);
  if (!file)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Failed to open file for writing";
    request->send(500, "application/json", json.as<String>());
    Serial.println("Failed to open file for writing");
    return;
  }
  serializeJson(json, file);
  file.close();
  json.clear();
  json["status"] = "ok";
  request->send(200, "application/json", json.as<String>());
}

void getIRsend(AsyncWebServerRequest *request)
{
  // IDのチェック
  int id = checkID(request);
  if (id == -1)
  {
    return;
  }

  if (id == 0)
  {
    JsonDocument json;
    json.clear();
    json["status"] = "error";
    json["message"] = "Invalid id";
    request->send(400, "application/json", json.as<String>());
    return;
  }

  JsonDocument json;
  File file = dataFS().open("/irRawData_" + String(id) + ".json", FILE_READ);
  if (!file)
  {
    json["status"] = "error";
    json["message"] = "File not found";
    request->send(404, "application/json", json.as<String>());
    return;
  }
  DeserializationError error = deserializeJson(json, file);
  if (error)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Invalid JSON";
    request->send(400, "application/json", json.as<String>());
    return;
  }

  if (json["rawData"].size() > 0)
  {
    uint16_t rawData[json["rawData"].size()];
    for (int i = 0; i < json["rawData"].size(); i++)
    {
      rawData[i] = json["rawData"][i];
    }
    irsend.sendRaw(rawData, json["rawData"].size(), 38);
  }
  json.clear();
  json["status"] = "ok";
  request->send(200, "application/json", json.as<String>());
}

bool prefixMatch(const char *str, const char *prefix)
{
  size_t prefixLen = strlen(prefix);
  size_t strLen = strlen(str);
  if (strLen < prefixLen)
    return false;
  return strncmp(str, prefix, prefixLen) == 0;
}

bool suffixMatch(const char *str, const char *suffix)
{
  size_t suffixLen = strlen(suffix);
  size_t strLen = strlen(str);
  if (strLen < suffixLen)
    return false;
  return strcmp(str + strLen - suffixLen, suffix) == 0;
}

void getIRList(AsyncWebServerRequest *request)
{
  fs::File dir = dataFS().open("/");
  if (!dir)
  {
    JsonDocument json;
    json.clear();
    json["status"] = "error";
    json["message"] = "Failed to open directory";
    request->send(500, "application/json", json.as<String>());
    return;
  }
  if (!dir.isDirectory())
  {
    JsonDocument json;
    json.clear();
    json["status"] = "error";
    json["message"] = "Not a directory";
    request->send(500, "application/json", json.as<String>());
    return;
  }
  Serial.println("Directory listing:");

  JsonDocument json;
  File file = dir.openNextFile();
  while (file)
  {
    if (file.isDirectory())
    {
      file.close();
      file = dir.openNextFile();
      continue;
    }

    const char *prefix = "irRawData_";

    Serial.println(file.name());
    if (prefixMatch(file.name(), prefix))
    {
      JsonDocument data;
      DeserializationError error = deserializeJson(data, file);
      if (error)
      {
        Serial.println("Failed to parse JSON");
        file.close();
        file = dir.openNextFile();
        continue;
      }
      // rawDataだけを削除じてjsonに追加
      data.remove("rawData");
      if (data["name"].isNull())
      {
        data["name"] = "";
      }
      json["data"].add(data);
      Serial.println("id: " + String(data["id"].as<int>()));
    }
    file.close();
    file = dir.openNextFile();
  }
  dir.close();
  json["status"] = "ok";
  request->send(200, "application/json", json.as<String>());
}

void deleteIR(AsyncWebServerRequest *request)
{
  // IDのチェック
  int id = checkID(request);
  if (id == -1)
  {
    return;
  }

  Serial.println("Delete IR: " + String(id));

  String fileName = "/irRawData_" + String(id) + ".json";
  if (dataFS().remove(fileName))
  {
    JsonDocument json;
    json.clear();
    json["status"] = "ok";
    request->send(200, "application/json", json.as<String>());
  }
  else
  {
    JsonDocument json;
    json.clear();
    json["status"] = "error";
    json["message"] = "not found";
    request->send(404, "application/json", json.as<String>());
  }
}

void putNameUpdate(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
  // IDのチェック
  int id = checkID(request);
  if (id == -1)
  {
    return;
  }

  if (index + len != total)
    return;

  String fileName = "/irRawData_" + String(id) + ".json";
  JsonDocument json;
  File file = dataFS().open(fileName, FILE_READ);
  if (!file)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "not found";
    request->send(404, "application/json", json.as<String>());
    return;
  }
  DeserializationError error = deserializeJson(json, file);
  if (error)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Invalid JSON";
    request->send(400, "application/json", json.as<String>());
    return;
  }
  file.close();

  // 名前の更新
  if (index == 0)
  {
    requestBody = "";
  }
  requestBody += String((char *)data).substring(0, len);

  JsonDocument jsonBody;
  if (index + len != total)
    return;

  error = deserializeJson(jsonBody, requestBody);
  // エラー処理
  if (error)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Invalid JSON";
    request->send(400, "application/json", json.as<String>());
    return;
  }
  json["name"] = jsonBody["name"];
  // 更新したデータを保存
  file = dataFS().open(fileName, FILE_WRITE);
  if (!file)
  {
    JsonDocument json;
    json.clear();
    json["status"] = "error";
    json["message"] = "Failed to open file for writing";
    request->send(500, "application/json", json.as<String>());
    return;
  }
  serializeJson(json, file);
  file.close();

  JsonDocument responseJson;
  responseJson.clear();
  responseJson["status"] = "ok";
  request->send(200, "application/json", responseJson.as<String>());
}

void onNotFound(AsyncWebServerRequest *request)
{
  JsonDocument json;
  json.clear();
  json["status"] = "error";
  json["message"] = "Not found";
  request->send(404, "application/json", json.as<String>());
}

void postWiFi(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
  // WiFiのSSIDとパスワードを受け取る
  if (index == 0)
  {
    requestBody = "";
  }
  requestBody += String((char *)data).substring(0, len);

  JsonDocument json;
  if (index + len != total)
    return;

  DeserializationError error = deserializeJson(json, requestBody);
  // エラー処理
  if (error)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Invalid JSON";
    request->send(400, "application/json", json.as<String>());
    return;
  }

  Serial.println("WiFi: " + json.as<String>());

  if (json["ssid"] == "")
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "SSID is null";
    request->send(400, "application/json", json.as<String>());
    return;
  }
  else if (json["password"] == "")
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Password is null";
    request->send(400, "application/json", json.as<String>());
    return;
  }

  if (json["ipaddress"] != "" && json["netmask"] != "" && json["gateway"] != "")
  {
    // IPアドレスの設定
    IPAddress netmask;
    if (!netmask.fromString(json["netmask"].as<String>()))
    {
      json.clear();
      json["status"] = "error";
      json["message"] = "Invalid netmask";
      request->send(400, "application/json", json.as<String>());
      return;
    }
    IPAddress ipaddress;
    if (!ipaddress.fromString(json["ipaddress"].as<String>()))
    {
      json.clear();
      json["status"] = "error";
      json["message"] = "Invalid ipaddress";
      request->send(400, "application/json", json.as<String>());
      return;
    }
    IPAddress gateway;
    if (!gateway.fromString(json["gateway"].as<String>()))
    {
      json.clear();
      json["status"] = "error";
      json["message"] = "Invalid gateway";
      request->send(400, "application/json", json.as<String>());
      return;
    }
    if (!WiFi.config(ipaddress, gateway, netmask))
    {
      json.clear();
      json["status"] = "error";
      json["message"] = "Failed to set IP address";
      request->send(500, "application/json", json.as<String>());
      return;
    }
  }

  // WiFiのSSIDとパスワードを保存
  File file = dataFS().open("/wifi.json", FILE_WRITE);
  if (!file)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Failed to open file for writing";
    request->send(500, "application/json", json.as<String>());
    return;
  }
  serializeJson(json, file);
  file.close();

  json.clear();
  json["status"] = "ok";
  json["message"] = "WiFi connected";
  json["ip"] = WiFi.localIP().toString();
  request->send(200, "application/json", json.as<String>());
  rebootFlag = true;
}

void triggerOTAUpdate(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
  if (index == 0)
  {
    requestBody = "";
  }
  requestBody += String((char *)data).substring(0, len);

  if (index + len != total)
    return;

  if (httpOtaInProgress.load() || httpOtaPending.load())
  {
    sendJsonError(request, 409, "OTA already in progress");
    return;
  }

  JsonDocument json;
  DeserializationError error = deserializeJson(json, requestBody);
  if (error)
  {
    sendJsonError(request, 400, "Invalid JSON");
    return;
  }

  if (!isValidOtaPassword(json))
  {
    sendJsonError(request, 401, "Invalid OTA password");
    return;
  }

  String url = json["ota_url"].as<String>();
  if (url.length() == 0)
  {
    sendJsonError(request, 400, "OTA URL is not set");
    return;
  }

  if (!url.startsWith("http://") && !url.startsWith("https://"))
  {
    sendJsonError(request, 400, "OTA URL must start with http:// or https://");
    return;
  }

  if (!scheduleHttpOTA(url))
  {
    sendJsonError(request, 409, "OTA already in progress");
    return;
  }

  json.clear();
  json["status"] = "ok";
  json["message"] = "OTA update scheduled";
  request->send(202, "application/json", json.as<String>());
}

JsonDocument jsonReadFile(String fileName)
{
  File file = dataFS().open(fileName, FILE_READ);
  if (!file)
  {
    Serial.println("Failed to open file for reading");
    return JsonDocument();
  }
  JsonDocument json;
  DeserializationError error = deserializeJson(json, file);
  if (error)
  {
    Serial.println("Failed to parse JSON file: " + fileName);
    file.close();
    return JsonDocument();
  }
  file.close();
  return json;
}

void getConfig(AsyncWebServerRequest *request)
{
  JsonDocument json;
  JsonDocument wifi = jsonReadFile("/wifi.json");
  if (wifi.isNull())
  {
    json["status"] = "error";
    json["message"] = "Failed to read wifi.json";
    request->send(500, "application/json", json.as<String>());
    return;
  }
  json["wifi"] = wifi;
  json["ota_url"] = getHttpOtaUrl();

  fs::File dir = dataFS().open("/");
  if (!dir)
  {
    JsonDocument json;
    json.clear();
    json["status"] = "error";
    json["message"] = "Failed to open directory";
    request->send(500, "application/json", json.as<String>());
    return;
  }

  File file = dir.openNextFile();
  while (file)
  {
    if (file.isDirectory())
    {
      file.close();
      file = dir.openNextFile();
      continue;
    }

    const char *prefix = "irRawData_";

    Serial.println(file.name());
    if (prefixMatch(file.name(), prefix))
    {
      JsonDocument data;
      DeserializationError error = deserializeJson(data, file);
      if (error)
      {
        Serial.println("Failed to parse JSON");
        file.close();
        file = dir.openNextFile();
        continue;
      }
      json["ir"].add(data);
      Serial.println("id: " + String(data["id"].as<int>()));
    }
    file.close();
    file = dir.openNextFile();
  }
  dir.close();
  json["status"] = "ok";
  request->send(200, "application/json", json.as<String>());
}

void getStatus(AsyncWebServerRequest *request)
{
  JsonDocument json;
  json["status"] = "ok";
  json["hostname"] = OTA_HOSTNAME;
  json["ip_address"] = WiFi.localIP().toString();
  json["wifi_connected"] = WiFi.status() == WL_CONNECTED;
  json["ap_mode"] = WiFi.getMode() == WIFI_AP;
  json["ota_in_progress"] = httpOtaInProgress.load();
  json["ota_pending"] = httpOtaPending.load();
  json["free_heap"] = ESP.getFreeHeap();
  json["sketch_size"] = ESP.getSketchSize();
  json["free_sketch_space"] = ESP.getFreeSketchSpace();
  json["uptime_ms"] = millis();
  request->send(200, "application/json", json.as<String>());
}

void postConfig(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total)
{
  // 設定ファイルの更新
  if (index == 0)
  {
    requestBody = "";
  }
  requestBody += String((char *)data).substring(0, len);

  JsonDocument json;
  if (index + len != total)
    return;

  Serial.println("Request Body: " + requestBody);

  DeserializationError error = deserializeJson(json, requestBody);
  // エラー処理
  if (error)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Invalid JSON";
    request->send(400, "application/json", json.as<String>());
    return;
  }

  if (json["wifi"].isNull())
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Invalid wifi config";
    request->send(400, "application/json", json.as<String>());
    return;
  }
  File file = dataFS().open("/wifi.json", FILE_WRITE);
  if (!file)
  {
    json.clear();
    json["status"] = "error";
    json["message"] = "Failed to open file for writing";
    request->send(500, "application/json", json.as<String>());
    return;
  }
  serializeJson(json["wifi"], file);
  file.close();

  if (!json["ota_url"].isNull())
  {
    setHttpOtaUrl(json["ota_url"].as<String>());
  }

  for (int i = 0; i < json["ir"].size(); i++)
  {
    String fileName = "/irRawData_" + String(json["ir"][i]["id"].as<int>()) + ".json";
    File file = dataFS().open(fileName, FILE_WRITE);
    if (!file)
    {
      json.clear();
      json["status"] = "error";
      json["message"] = "Failed to open file for writing";
      request->send(500, "application/json", json.as<String>());
      return;
    }
    serializeJson(json["ir"][i], file);
    file.close();
  }

  json.clear();
  json["status"] = "ok";
  json["message"] = "Config updated";
  request->send(200, "application/json", json.as<String>());

  rebootFlag = true;
}

void webServer()
{
  // Web Server
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Origin", "*");
  DefaultHeaders::Instance().addHeader("Access-Control-Allow-Headers", "*");
  server.on("^\\/api\\/ir\\/recive\\/([0-9]+)$", HTTP_GET, getIRrecive);
  server.on("^\\/api\\/ir\\/send\\/([0-9]+)$", HTTP_GET, getIRsend);
  server.on("^\\/api\\/ir\\/data\\/([0-9]+)$", HTTP_DELETE, deleteIR);
  server.on("^\\/api\\/ir\\/data\\/([0-9]+)$", HTTP_PUT, [](AsyncWebServerRequest *request) {}, NULL, putNameUpdate);
  server.on("/api/ir/list", HTTP_GET, getIRList);
  server.on("/api/config", HTTP_GET, getConfig);
  server.on("/api/config", HTTP_POST, [](AsyncWebServerRequest *request) {}, NULL, postConfig);
  server.on("/api/wifi", HTTP_POST, [](AsyncWebServerRequest *request) {}, NULL, postWiFi);
  server.on("/api/status", HTTP_GET, getStatus);
  server.on("/api/ota-update", HTTP_POST, [](AsyncWebServerRequest *request) {}, NULL, triggerOTAUpdate);
  server.serveStatic("/", SPIFFS, "/web/").setDefaultFile("index.html").setTryGzipFirst(true);
  server.onNotFound(onNotFound);
  server.begin();
}

const int PIN_WIFI_RESET = 2;

void setup()
{
  // WiFi DeleteのPINを設定
  pinMode(PIN_WIFI_RESET, INPUT);

  Serial.begin(115200);
  bool storageMounted = StorageFS.begin(true, STORAGE_FS_BASE, 10, STORAGE_FS_LABEL);
  if (!SPIFFS.begin(true, WEB_FS_BASE, 10, WEB_FS_LABEL))
  {
    Serial.println("SPIFFS Mount Failed");
    return;
  }
  if (!storageMounted)
  {
    Serial.println("StorageFS unavailable, using SPIFFS for data and disabling filesystem OTA");
    DataFS = &SPIFFS;
  }
  else
  {
    WebFSOTAEnabled = true;
  }
  // WiFiの初期化
  initWiFi();

  // Web Serverの初期化
  webServer();

  // OTAの初期化
  initOTA();

  // タイムゾーンの設定
  configTime(9 * 3600, 0, NTP_SERVER);

  irrecv.setUnknownThreshold(kMinUnknownSize);
  irrecv.setTolerance(kTolerancePercentage);
  irrecv.enableIRIn();
  irsend.begin();
}

int wifiErrorCount = 0;

void loop()
{

  // WiFiのリセット
  // リセットボタンが押された場合、WiFiの設定を削除して再起動
  if (digitalRead(PIN_WIFI_RESET) == HIGH)
  {
    Serial.println("WiFi reset");
    resetWiFi();
    ESP.restart();
  }

  // OTAの処理
  if (WiFi.status() == WL_CONNECTED || WiFi.getMode() == WIFI_AP)
  {
    ArduinoOTA.handle();
  }

  String scheduledOtaUrl;
  if (takeScheduledHttpOTA(scheduledOtaUrl))
  {
    runHttpOTA(scheduledOtaUrl);
  }

  // WiFiの状態監視
  if (WiFi.status() != WL_CONNECTED && WiFi.getMode() != WIFI_AP)
  {
    wifiErrorCount++;
    if (wifiErrorCount > 50)
    {
      Serial.println("WiFi error");
      wifiErrorCount = 0;
      ESP.restart();
    }
  }
  if (WiFi.status() == WL_CONNECTED && WiFi.getMode() != WIFI_AP)
  {
    // gatewayにpingを送信
    if (!Ping.ping(WiFi.gatewayIP(), 5))
    {
      Serial.println("Ping failed");
      wifiErrorCount++;
      if (wifiErrorCount > 5)
      {
        Serial.println("WiFi error");
        wifiErrorCount = 0;
        ESP.restart();
      }
    }
    else
    {
      wifiErrorCount = 0;
    }
  }
  if (rebootFlag)
  {
    delay(1000);
    Serial.println("Rebooting...");
    ESP.restart();
  }
  delay(100);
}
