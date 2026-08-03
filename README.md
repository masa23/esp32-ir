# esp32-ir

## OTA update

初回はUSBで通常の `esp32dev` 環境を書き込んでください。以後、ESP32がWi-Fiにつながっていれば `esp32dev_ota` 環境でOTA更新できます。

HTTP OTA と Web UI 配信用の SPIFFS を両立するため、`partitions_ota_512k_spiffs.csv` パーティションを使います。この構成は OTA 用 app 領域を約 1.7MB x2、Wi-Fi 設定や IR データ用の `storage` を 320KB、gzip 圧縮済み Web UI 配信用の `spiffs` を 192KB 確保します。`uploadfs` は Web UI 配信用の `spiffs` だけを更新するため、`/wifi.json` や `/irRawData_*.json` は消えません。以前のファームウェアを書き込んだ ESP32 は OTA だけではパーティションテーブルを更新できないため、`Begin ERROR: Bad Size Given`、`too large ... > 1310720`、`SPIFFS_write error(-10001): File system is full` が出る場合や、この storage 分離を有効化する場合は、USBで一度 `esp32dev` 環境を書き込んでください。ファームだけを OTA 更新した場合は旧 SPIFFS を設定保存先として起動しますが、設定消失を避けるため `uploadfs` は失敗します。既存の設定を残したい場合は、USB 書き込み前に設定画面から `config.json` をダウンロードして、書き込み後にアップロードしてください。

```sh
cd esp32
platformio run -e esp32dev --target upload
```

```sh
cd esp32
platformio run -e esp32dev_ota --target upload
```

`ESP32-IR.local` で名前解決できない環境では、IPアドレスを指定してください。

```sh
cd esp32
platformio run -e esp32dev_ota --target upload --upload-port 192.168.x.x
```

Web UIを更新した場合はSPIFFSもOTAで更新できます。

```sh
make prepare_web
cd esp32
platformio run -e esp32dev_ota --target uploadfs --upload-port 192.168.x.x
```

storage パーティションへ初期ファイルを配置する場合は、`esp32/storage_data/` に `/wifi.json` や `/irRawData_*.json` として配置したいファイルを置き、USB接続した状態で専用ターゲットを実行してください。`uploadstorage` は storage パーティション全体を上書きするため、初回投入や明示的に初期化したい場合だけ使ってください。`storage_data` が存在しない、または空の場合は誤消去を避けるため失敗します。

```sh
cd esp32
platformio run -e esp32dev --target buildstorage
platformio run -e esp32dev --target uploadstorage --upload-port /dev/ttyUSB0
```

OTAホスト名は既定で `ESP32-IR`、ポートは `3232`、認証パスワードは `esp32-ir` です。必要なら `platformio.ini` の `build_flags` で `OTA_HOSTNAME`、`OTA_PORT`、`OTA_PASSWORD` を上書きし、`upload_flags` の `--auth` も同じ値に変更してください。

## HTTP OTA update

`github.com/masa23/ESP32-OTA` を参考に、ファームウェア URL を指定して ESP32 自身が `firmware.bin` を取得する HTTP OTA も利用できます。

```sh
curl -X POST http://<esp32-ip>/api/ota-update \
  -H 'Content-Type: application/json' \
  -d '{"ota_url":"http://<server>/firmware.bin","password":"esp32-ir"}'
```

設定画面の「OTA 更新」からも同じ API を実行できます。状態確認は `GET /api/status` です。HTTP OTA は更新を予約してからメインループで実行し、成功後に自動再起動します。HTTP OTA と Web UI の両方を収めるため、`esp32dev` 環境は `partitions_ota_512k_spiffs.csv` パーティションを使用します。
