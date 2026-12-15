# Example apps

Two minimal PortalOS apps, described in [`../APP_FORMAT.md`](../APP_FORMAT.md):

- `hello-app`: a fullscreen app (`"type": "app"`). It only writes to its log and counts its launches in its data folder.
- `hello-service`: a background service (`"type": "service"`) with start, stop and status scripts.

Try one on the device by copying its folder to `/mnt/SDCARD/PortalOS/apps/` and opening *Store → My Apps*, or package it:

```sh
cd hello-service && zip -r ../hello-service-1.0.0.zip . && cd ..
sha256sum hello-service-1.0.0.zip
```
