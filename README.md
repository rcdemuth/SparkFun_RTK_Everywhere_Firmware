DIY RTK Surveyor Builder (fork of SparkFun RTK Everywhere)
===========================================================

This fork runs SparkFun's RTK Everywhere firmware (synced to **v3.5**; this fork's version is **v3.5u**, "u" for universal) on low-cost DIY hardware. You pick a board, GNSS receiver, IMU, display, buttons, LEDs, LoRa radio and battery parts, set every pin in a web GUI, and get real GNSS+IMU tilt compensation from cheap sensors. Stock SparkFun hardware still works.

* **Boards (all built in CI):**
  * **RTK Everywhere (full firmware):** 21 ESP32 / ESP32-S3 boards, among them the BlueSMiRF v2, DevKitC, WROVER, CYD 2.8 and 3.5, ESP32-S3-DevKitC-1, AI-S3, S3 SuperMini, T-Display-S3, Heltec WiFi LoRa 32 V3 and Wireless Paper, ESP32 Lite, LoRa32 V2.1, LOLIN S3 Pro, ES3C28P, TENSTAR T-Display, T-Beam Supreme, XIAO S3, M5Stack CoreS3 and Core2, and Feather S3.
  * **RTK Lite (lighter firmware):** ESP32-C3 / C6 boards, Raspberry Pi Pico / Pico W / Pico 2 W and LilyGO T-Echo.
* **Board hardware:** the board's own screen (TFT, OLED, e-paper or LCD), touch, buttons, encoder, keypad, LEDs and LED strips, LoRa radio and power chip are driven by the firmware.
* **Receivers:**
  * Auto-detected: Quectel LG290P (Waveshare and others), Unicore UM980/UM981S/UM982/UM960, u-blox ZED-F9P/ZED-X20P.
  * Chosen in settings: Bynav and WitMotion WTRTK-M, ComNav/SinoGNSS, Allystar, SkyTraq, NavSpark, Quectel LC29H / LG69T, ST Teseo, ICOE CM260R, any NMEA receiver.
* **Tilt:**
  * UM981S built-in tilt, or the FMI IM19.
  * A 12-state EKF on the ESP32 for low-cost IMUs (Hipnuc, WitMotion, ST ISM330DHCX/LSM6DSV16X, TDK ICM-42688-P/ICM-20948, BNO085, MPU-6050 family, Yesense), with rock-to-align or dual-antenna heading.
  * Pole-tip lat/lon/height is written into the NMEA before Bluetooth.
* **Two web GUIs:** the **RTK Firmware Studio** (design, pins, cloud build, browser flasher; GitHub Pages) and the on-device **Web Config** (*DIY Hardware* card).

Start here: [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) · [docs/HARDWARE_INVENTORY.md](docs/HARDWARE_INVENTORY.md) · [docs/MEMORY.md](docs/MEMORY.md) · [docs/RTK_LITE.md](docs/RTK_LITE.md) · [docs/BUILDING.md](docs/BUILDING.md) · [docs/hardware/SUMMARY.md](docs/hardware/SUMMARY.md) · [docs/TILT.md](docs/TILT.md) · [docs/UPSTREAMS.md](docs/UPSTREAMS.md) · [docs/FIXES.md](docs/FIXES.md) · [docs/FIRMWARE_UPDATES.md](docs/FIRMWARE_UPDATES.md)

```bash
tools/setup-toolchain.sh        # once (Codespaces does this for you)
tools/build.sh esp32-devkitc    # -> build/esp32-devkitc/*_merged_flash_at_0x0.bin, flash at 0x0
tools/build_lite.sh raspberry-pi-pico-w   # RTK Lite -> build/lite/raspberry-pi-pico-w/*.uf2
```

Firmware updates come from this repository's releases (`firmware-binaries` branch), not from SparkFun. Nothing has been bench-tested on hardware yet.

---

SparkFun RTK Everywhere Firmware
===========================================================

The line of RTK Everywhere products offered by SparkFun all run identical firmware. The [RTK Everywhere firmware](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware) and this guide cover the following products:

<table class="table table-hover table-striped table-bordered">
	<tr align="center">
		<td><a href="https://www.sparkfun.com/sparkfun-rtk-evk.html"><img src="docs/img/SparkFun_RTK_EVK.png"></a></td>
		<td><a href="https://www.sparkfun.com/sparkpnt-rtk-facet-mosaic.html"><img src="docs/img/SparkFun-RTK-Facet-Mosaic-L-Band.png"></a></td>
		<td><a href="https://www.sparkfun.com/sparkfun-rtk-postcard.html"><img src="docs/img/SparkFun_RTK_Postcard_Small.png"></a></td>
	</tr>
	<tr align="center">
		<td><a href="https://www.sparkfun.com/sparkfun-rtk-evk.html">SparkFun RTK EVK (GPS-24342)</a></td>
		<td><a href="https://www.sparkfun.com/sparkpnt-rtk-facet-mosaic.html">SparkFun RTK Facet mosaic (GPS-24903)</a></td>
		<td><a href="https://www.sparkfun.com/sparkfun-rtk-postcard.html">SparkFun RTK Postcard (GPS-26916)</a></td>
	</tr>
	<tr align="center">
		<td><a href="https://docs.sparkfun.com/SparkFun_RTK_EVK/">Hookup Guide</a></td>
		<td><a href="https://docs.sparkfun.com/SparkFun_RTK_Facet_mosaic/">Hookup Guide</a></td>
		<td><a href="https://docs.sparkfun.com/SparkFun_RTK_Postcard/">Hookup Guide</a></td>
	</tr>
	<tr align="center">
		<td><a href="https://www.sparkfun.com/sparkfun-rtk-torch.html"><img src="docs/img/SparkFun_RTK_Torch.png"></a></td>
		<td><a href="https://www.sparkfun.com/sparkpnt-tx2.html"><img src="docs/img/SparkPNT_TX2.png"></a></td>
	</tr>
	<tr align="center">
		<td><a href="https://www.sparkfun.com/sparkfun-rtk-torch.html">SparkFun RTK Torch (GPS-25662)</a></td>
		<td><a href="https://www.sparkfun.com/sparkpnt-tx2.html">SparkPNT TX2 (GPS-29524)</a></td>
	</tr>
	<tr align="center">
		<td><a href="https://docs.sparkfun.com/SparkFun_RTK_Torch/">Hookup Guide</a></td>
		<td><a href="https://docs.sparkpnt.com/TX2/">Hookup Guide</a></td>
	</tr>
</table>

The [SparkFun RTK EVK](https://www.sparkfun.com/sparkfun-rtk-evk.html) is the perfect development platform for your fixed or mobile high-precision positioning and navigation needs. We called it the EVK (Evaluation Kit) as it truly covers all the options: L1 + L2 RTK GNSS, with cellular connectivity built-in. Regarding connectivity, the SparkFun RTK EVK has it all: WiFi / Bluetooth®, Ethernet and LTE cellular!

The [SparkFun RTK Facet mosaic](https://www.sparkfun.com/sparkpnt-rtk-facet-mosaic.html) is the gold standard. Featuring the mosaic-X5 GNSS module from Septentrio, the Facet mosaic can track all GNSS constellations and their current and future signals including PPP HAS E6/B2b.

The [SparkFun RTK Postcard](https://www.sparkfun.com/sparkfun-rtk-postcard.html) is a scalable DIY RTK device capable of running the RTK Everywhere Firmware. The LG290P RTK module lives at the heart of the RTK Postcard providing 10mm accuracy and L1/L2/L5 reception and is compatible with PPP E6 HAS/B2b services. Add the [Portability Shield](https://www.sparkfun.com/sparkfun-portability-shield.html) to add a display, battery charging and logging.

The [SparkFun RTK Torch](https://www.sparkfun.com/sparkfun-rtk-torch.html) is a centimeter-level GNSS receiver. With RTK enabled, these devices can output your location with 8mm horizontal and vertical [*accuracy*](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/accuracy_verification/) at up to 20Hz. It supports PPP Galileo E6 HAS and has built-in tilt compensation too!

The [SparkPNT TX2](https://www.sparkfun.com/sparkpnt-tx2.html) is the latest generation of the [SparkFun RTK Torch](https://www.sparkfun.com/sparkfun-rtk-torch.html). The perfect entry-level surveying tool, which is now compatible with iOS devices.

This repo houses the [RTK Product Manual](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware) and the firmware that runs on the SparkFun RTK product line including:

* [SparkPNT TX2](https://www.sparkfun.com/sparkpnt-tx2.html)
* [SparkFun RTK Torch](https://www.sparkfun.com/sparkfun-rtk-torch.html)
* [SparkFun RTK EVK](https://www.sparkfun.com/sparkfun-rtk-evk.html)

For compiled binaries of the firmware, please see [SparkFun RTK Everywhere Firmware Binaries](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware_Binaries).

Documentation
--------------

* **[RTK Everywhere Product Manual](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/)** - A detailed guide describing all the various software features of the RTK product line. Essentially it is a manual for the firmware in this repository.

Repository Contents
-------------------

* **/Firmware** - Source code for SparkFun RTK Everywhere Firmware as well as various feature unit tests
* **/Graphics** - Original bitmap icons for the display
* **/docs** - Markdown pages for the [RTK Product Manual](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/)

Repository Branch Structure
---------------------------

This repository has two long-term branches: `main` and `release_candidate`.

With respect to the firmware, `main` is a branch where only changes that are appropriate for all users are applied. Thus, following `main` means updating to normal releases, and perhaps bugfixes to those releases.

In contrast, `release_candidate` is where new code is added as it is developed.

The documentation source code is in docs/ on `main`. It is built automatically on push and stored in the branch `gh-pages`, from which it is served at the above URL. Documentation changes are pushed directly to main.

Release Process
---------------

A release is made by merging `release_candidate` back to `main`, and then applying a tag to that commit on `main`.

A pre-release is often created using the latest stable release candidate. These binaries will have extra debug statements turned on that will not be present in a formal release, but should not affect behavior of the firmware.

Building from Source
--------------------

For building the firmware, see the [Firmware README](Firmware/readme.md). For compiled binaries of the firmware, please see [SparkFun RTK Everywhere Firmware Binaries](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware_Binaries).

For the documentation, see [mkdocs.yml](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/mkdocs.yml) and [/workflows/mkdocs.yml](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/.github/workflows/mkdocs.yml).

For building the Uploader_GUI see [SparkFun_RTK_Firmware_Uploader](https://github.com/sparkfun/SparkFun_RTK_Firmware_Uploader). The pyinstaller executables are generated by the [/workflows](https://github.com/sparkfun/SparkFun_RTK_Firmware_Uploader/tree/main/.github/workflows)

For building the u-blox_Update_GUI see [u-blox_Update_GUI](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware_Binaries/tree/main/u-blox_Update_GUI) and the header comments of [RTK_u-blox_Update_GUI.py](https://github.com/sparkfun/SparkFun_RTK_Everywhere_Firmware/blob/main/u-blox_Update_GUI/RTK_u-blox_Update_GUI.py)

License Information
-------------------

This product is _**open source**_! Please see [License.md](./License.md) for more details.

Please feel free to [contribute](https://docs.sparkfun.com/SparkFun_RTK_Everywhere_Firmware/contribute/) to both the firmware and documentation.

Please use, reuse, and modify these files as you see fit. Please maintain attribution to SparkFun Electronics and release anything derivative under the same license.

Distributed as-is; no warranty is given.

- Your friends at SparkFun.
