# MCmacro04

A compact USB macro pad using low‑profile **Kailh Choc V2** mechanical switches. 
| Model | Key Count | Typical Use |
|-------|-----------|-------------|
| **MCmacro 04** | 4 keys | Copy / Paste / Undo / Redo |

---

## 🖼️ Gallery

![Image View](./images/mcmacro04_image.png)

---

## 📦 Features

- Low‑profile **Kailh Choc V2** mechanical switches  
- Ultra‑slim 4‑key layout（Choc spacing）  
- USB HID device with CH552 microcontroller
- Open-source hardware and firmware
- Four user-configurable assignments stored on the pad

---

## 🖥️ Supported OS

- Windows 10/11
- macOS (10.14+)
- Linux (kernel with HID support)

---

## 🔍 Hardware Resources
![PCB Top View](./images/mcmacro04_topview.png)  
- [Kicad ZIP](./hardware/mcmacro04_kicad.zip)  

---

## Melonite keymap editor

Flash the firmware once per MCmacro04, then use the editor to change any of the four keys over USB. Each key can send a keyboard shortcut with Ctrl, Shift, Alt and/or Cmd/Win, a media control, or nothing. The default assignments retain the original Copy, Paste, Undo and Redo shortcuts on their original switch pins.

1. Serve the `configurator/` directory on HTTPS or run the following command from the repository root and open [the local editor](http://localhost:8742) in desktop Chrome or Edge.

   ```sh
   python3 -m http.server 8742 --bind 127.0.0.1 --directory configurator
   ```

2. Plug in the pad with a USB data cable. Click **Connect pad** and choose **MCmacro** in the device picker. Only firmware with the configuration interface appears. On Linux, the current user also needs access to the pad’s hidraw device.
3. With the USB connector pointing away from you, choose the matching key on screen. Pick its action and modifiers, and repeat for the other keys. **Cmd / Win** sends Command on macOS or the Windows key on Windows.
4. Click **Save to pad**. The editor reads the assignments back and confirms the save. The pad remembers them after reconnecting or moving to another computer. Normal keyboard use works with the browser closed.

The editor is a static site with local assets. To share it with recipients, host the contents of `configurator/` together on HTTPS.

## Build and flash the firmware

Open [the MCmacro04 sketch](./firmware/mcmacro04/mcmacro04.ino) in Arduino IDE with the [CH55xDuino board package](https://github.com/DeqingSun/ch55xduino). Select **CH552 Board**, **USER CODE w/ 148B USB ram**, **24 MHz (internal), 5V**, **P3.6 (D+) pull-up**, and **USB** upload. Build with **Verify**. For a CLI build with CH55xDuino 0.0.26, run the following command.

```sh
arduino-cli compile --fqbn 'CH55xDuino:mcs51:ch552:usb_settings=user148' firmware/mcmacro04
```

For the initial flash or a firmware upgrade, unplug the pad, bridge **TP1 and TP2** with tweezers while plugging in USB, release them, and click **Upload**. Replug normally to use the editor. Keymap changes use the running firmware and require only **Save to pad**.

Run `tests/run.sh` with a C compiler and Node.js 22.7+ to check keymap persistence and the configurator report protocol.

---

## 📄 License

This project uses dual licenses:

- **Firmware and source code**: [MIT License](./LICENSE-MIT.txt)
- **Schematics, PCB layout, and documents**: [CC BY 4.0](./LICENSE-CCBY.txt)

© 2025 QuadState

---

## 🆔 USB PID Registration

The firmware uses the registered QuadState MCmacro VID `0x1209` and PID `0xEC00`. The keyboard and the configurator use separate HID interfaces. [MCmacro registration](https://pid.codes/1209/EC00/)

---

## 💬 Contact & Feedback

Please use [GitHub Issues](https://github.com/QuadState/mcmacro/issues) for questions, bugs, or feedback.  
We welcome contributions, suggestions, and improvements!

---