# esp32-ir

## OTA update

初回はUSBで通常の `esp32dev` 環境を書き込んでください。以後、ESP32がWi-Fiにつながっていれば `esp32dev_ota` 環境でOTA更新できます。

HTTP OTA と Web UI 配信用の SPIFFS を両立するため、`partitions_ota_512k_spiffs.csv` パーティションを使います。この構成は OTA 用 app 領域を約 1.7MB x2、SPIFFS を 512KB 確保します。以前のファームウェアを書き込んだ ESP32 は OTA だけではパーティションテーブルを更新できないため、`Begin ERROR: Bad Size Given`、`too large ... > 1310720`、`SPIFFS_write error(-10001): File system is full` が出る場合は、USBで一度 `esp32dev` 環境を書き込んでください。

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
cd esp32
platformio run -e esp32dev_ota --target uploadfs --upload-port 192.168.x.x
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
