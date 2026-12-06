# OTA Update

## Default

The ESP32 OTA (Over-The-Air) process allows firmware updates to be performed on ESP32 devices wirelessly, without the need for physical access to the device. The new firmware will be downloaded to your device (the device must therefore be connected to an uplink network with internet access). After that it will be installed, followd by a reboot and the new firmware becomes active. 


![image](ota.png)

![image](otalog.png)

## Updates with custom URL

It is also possible to specify a different URL for the update. This can be used, for example, to host your own version. On the **Advanced** page, enter the URL in **Custom OTA URL** and click **Apply**. The URL may contain up to 199 characters and must point directly to the firmware image, including the `.bin` extension. The chip-specific suffix is not appended when a custom URL is configured.

The value is stored as the `ota_url` NVS key in the `esp32_nat` namespace. It can also be configured over the serial connection:

```
nvs_namespace esp32_nat
nvs_set ota_url str -v http://192.168.0.20/firmware.bin 
```

Leave the field empty to erase the custom URL and use the default update source again.

![image](ota_custom.png)
