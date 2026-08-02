# esp32-ir

## OTA update

初回はUSBで通常の `esp32dev` 環境を書き込んでください。以後、ESP32がWi-Fiにつながっていれば `esp32dev_ota` 環境でOTA更新できます。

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
