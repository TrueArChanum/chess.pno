# ♟️ chess.pno

> //NOTE: 🏗️ UNDER CONSTRUCTION! 🚧

**Twilight_Chess** was once a Part of "Optolith Engine"; now it is packaged as a Penetrizzel Native Object (.pno).

---

https://github.com/user-attachments/assets/18d80814-e635-4c97-b3e3-6bbe452df682

---

<details>
<summary>  💾 About Penetrizzel </summary>

chess.pno is part of **Penetrizzel**, a self-contained retro-style gaming platform inspired by the MS-DOS floppy disk era.

**No Godot. No Unity. No Unreal. No SDL. Just freestanding C and Assembly.**

Penetrizzel is designed to boot directly from a USB stick, without requiring an HDD or SSD.

### Platform highlights

- **CPU:** 32-bit x86 protected mode
- **Languages:** Freestanding C99 + NASM Assembly
- **Boot:** Legacy BIOS and UEFI
- **Graphics:** VGA Mode X, 320×240, 8-bit framebuffer
- **Sound:** PC Beeper and HDA Audio
- **USB:** xHCI, USB Mouse, Keyboard and Mass Storage
- **Storage:** Flat-Address Storage (FAS)
- **Applications:** PNO (Penetrizzel Native Object)

</details>

---

### 🫦 chess.pno features

🎮 Controls:

Use Left-Mouse-Button to click a "Piece".

Use Middle-Mouse-Button to scan a "Piece".

Toggle sides (Black or White) via F5 Key.

Toggle AI difficulty via F6 Key:
- Electronic Computer
- Optronic Computer
- Positronic Computer (default)
- Cybertronic Computer
- Moleculartronic Computer
- Quantumtronic Computer
- Singularitronic Computer (! high CPU load !)
  
> //WARNING: only use higher settings if u actually own a powerful Computer... and not a Toaster!
> Otherwise u might encounter a "brief" hang up/Freeze, while the AI is "thinking"...

Un-do move via F7 Key. (SPAM IT, if AI interferes...)

FEN text input via F8 Key

FEN TEST via F9 Key

1-versus-1 Multiplayer //NOTE: not available yet!

---

## 🛠️ Building

The project includes a build script:

bash

```bash
./build_chess.sh
```

> //TODO:
Build instructions:

## don't forget to make the "build_chess.sh" executable!

## run
/emulator ⛧ ./build_chess.sh 


## This will create this folder + stuff:
/emulator/build ⛧ ls
chess.elf  chess.map  chess.pno  include  obj  unresolved.txt

## "chess.pno"
is the important file.


## U need to copy this file into the PNO folder of Penetrizzel:
/Penetrizzel/Kernel/PNO ⛧ ls
chess.pno  clown.pno  wurm.pno
> //TODO not yet available...

---

<details>
<summary> ⚠️ Limitations </summary>

Penetrizzel is a work in progress.

- USB support is still experimental and can be unreliable.
- HDA audio support is limited to selected hardware.
- PNO is still evolving; application loading and execution have some hardcoded limitations.
- No multitasking or multithreading.

</details>

---

### Credits ❤️‍🔥

- [CREDITS.txt](https://github.com/TrueArChanum/chess.pno/blob/main/games/Twilight_Chess/CREDITS.txt)

---

### License files

- [LICENSE.txt](games/LICENSE.txt)

All original components remain subject to their respective licenses.

---

**Best regards,**

**⛧ ArChanum**
