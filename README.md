# iphone-android

Real Android 17 on old iPhones. It runs on the phone itself. It is not an emulator.

<img src="docs/iphone8.jpg" alt="Android 17 on iPhone 8" width="300">

The phone boots with the checkm8 bootrom exploit. A Mac sends Linux to the phone over the cable on every boot. Android lives on the phone storage. iOS is replaced. Nothing is changed inside the phone hardware.

A Linux computer works too. It builds everything and starts the phone. This was tested on a real computer with Linux Mint 22.3 and a real phone. See [Linux (experimental)](#linux-experimental).

```mermaid
flowchart TD
    A["Mac: start.sh"] -->|USB cable| B["checkm8 bootrom exploit"]
    B --> C["m1n1 boot loader"]
    C --> D["Linux kernel<br/>Orchard Linux plus the patch in this project"]
    D --> E["Android 17<br/>official Google Cuttlefish build 16968706<br/>plus the small odm part from this project"]
    E --> F["Apps<br/>the GPU draws the screen<br/>GPU driver from x-droid"]
```

## Contents

- [Supported devices](#supported-devices)
- [What works](#what-works)
- [Before you start](#before-you-start)
- [Install](#install)
- [Start Android](#start-android)
- [Update](#update)
- [Start from another Mac](#start-from-another-mac)
- [Help](#help)
- [Linux (experimental)](#linux-experimental)
- [Project layout](#project-layout)
- [Credits](#credits)
- [License](#license)

## Supported devices

| Device | Chip | Status |
| --- | --- | --- |
| iPhone 8 | A11 | **Supported.** Tested on model A1905. |
| iPhone 8 Plus | A11 | **Supported.** Tested by the community. |
| iPhone X | A11 | **Experimental.** Stops at the Android logo. |
| iPad mini 4 | A8 | **Experimental.** Linux starts. Android does not start yet. |

**Possible but not ported yet:** any Apple device with a bootrom exploit. That is every iPhone and iPad and iPod touch with a chip up to A13 (iPhone 11). 32-bit devices (A5 and A6) need a 32-bit build of Android.

**Not possible:** devices with A14 and newer (iPhone 12 and newer). They have no bootrom exploit.

## What works

| Feature | iPhone 8 | iPhone 8 Plus | iPhone X | iPad mini 4 |
| --- | --- | --- | --- | --- |
| Linux starts | Yes | Yes | Yes | Yes |
| Android starts | Yes | Yes | Stops at the Android logo | No |
| Screen | Yes | Yes | Logo only | Linux text only |
| Correct screen colors | Yes | Should work. Not tested yet. | Not tested | - |
| Touchscreen | Yes | Yes | - | - |
| Wi-Fi | Yes | Yes | - | - |
| Volume buttons | Yes | Yes | - | - |
| Apps and the web browser | Yes | Yes | - | - |
| GPU acceleration | Yes. OpenGL ES 3.0. | Yes. OpenGL ES 3.0. | - | - |
| Front camera | Yes | Yes | - | - |
| Rear camera | Yes | Should work. Not tested yet. | - | - |
| Flashlight | Yes | Yes | - | - |
| Battery percent | Yes | Yes | - | - |
| Charging | Yes. Tested near full on a Mac cable. | Should work. Not tested yet. | - | - |
| Sleep with the screen off | Yes. Wi-Fi stays on. The side button wakes it. It is a light sleep and uses more battery than iOS. | Should work. Not tested yet. | - | - |
| Heat control with the iOS limits | Yes. It starts to slow the CPU and the GPU down at about 80 C. Under a heavy load the chip can still get hotter. | Should work. Not tested yet. | Not tested | - |
| Sound | No | No | - | - |
| Screen brightness | Yes | Should work. Not tested yet. | - | - |
| Home button | No | No | - | - |
| Bluetooth | No | No | - | - |
| Calls and mobile data | No | No | - | - |

**-** means Android does not get that far on this device yet.

## Before you start

- **This erases iOS.** You can get iOS back later with a normal restore in Finder.
- The phone needs the Mac every time it turns on. On Linux see [Linux (experimental)](#linux-experimental).
- You need a Mac with about 45 GB of free space. Apple Silicon and Intel both work. Intel is less tested.
- You need a Lightning cable. A USB-A cable through an adapter works best.
- Some antivirus apps call palera1n and gaster and irecovery malware. They start the phone with the checkm8 bug. Do not delete them.

## Install

You do this only once. How to read the steps:

- Every gray box is **one command**. Copy it into Terminal and press Return. Wait until it ends. Then do the next box.
- Terminal is in Applications > Utilities > Terminal.
- A new Terminal window starts in your home folder. So the first command in a new window is always `cd ~/iphone-android`.
- If a command stops with an error run it again. If it stops again open an issue with a screenshot.

### Step 1. Prepare the Mac

About 30 minutes.

**1.1** Install Homebrew from [brew.sh](https://brew.sh). At the end Homebrew shows **Next steps** with a few commands. Run them too. If Homebrew does not work on your Mac install [MacPorts](https://www.macports.org/install.php) instead.

**1.2** Download this project:

```
git clone https://github.com/lkjhgcffo/iphone-android ~/iphone-android
```

```
cd ~/iphone-android
```

**1.3** Install all tools. It also makes a small Linux computer inside the Mac for the build. With MacPorts it asks for your Mac password once.

```
sh steps/1-setup-mac.sh
```

**1.4** Open System Settings > Privacy & Security. Find **Allow accessories to connect**. Set it to **Always**. You can set it back when you stop using this project.

### Step 2. Get the Apple files

About 5 minutes. These files belong to Apple so they are not in this project. The script takes them from the official iOS 16.7.16 files.

```
sh steps/2-get-apple-files.sh
```

### Step 3. Build

About 30 to 60 minutes. It builds Linux and m1n1 and the GPU driver.

```
sh steps/3-build.sh
```

### Step 4. Get Android

About 15 minutes. It downloads Android from Google (1.1 GB).

```
sh steps/4-get-android.sh
```

### Step 5. Install Android on the phone

**This erases iOS.** You use three Terminal windows: A and B and C. A new window opens with Cmd+N.

**5.1 Window A.** Connect the phone. Start a small Linux on the phone:

```
sh start.sh linux
```

Then put the phone in DFU mode. The terminal shows a timer:

1. Press Return when it asks.
2. Hold **side + volume down** together.
3. Let go of **side**. Keep holding **volume down**.

The phone screen stays black in DFU mode. That is normal. If you see `DFU mode device disconnected` and nothing happens unplug the cable from the iPhone and plug it back in. It worked when the phone screen shows text and stops.

**5.2 Window B.** This window gives the files to the phone. Leave it open until the end of step 5.

```
cd ~/iphone-android/out
```

```
python3 -m http.server 8000 --bind 172.16.42.2
```

**5.3 Window C.** This window talks to the phone. Everything you type here runs on the phone.

```
nc 172.16.42.1 23
```

```
cat /sys/block/nvme0n1/size
```

It shows one number. Write it down. This is your **SIZE**.

**5.4 Window A.** If it is still busy open a new window and type `cd ~/iphone-android` first. Put your number instead of `SIZE`:

```
limactl shell iphone-android sh tools/mkgpt.sh SIZE
```

The last line says `backup lba` and a number. Write it down. This is your **LBA**.

**5.5 Window C.** Type these one by one. In the fourth one put your number instead of `LBA`.

```
wget -O /tmp/p.bin http://172.16.42.2:8000/gpt-primary.bin
```

```
wget -O /tmp/b.bin http://172.16.42.2:8000/gpt-backup.bin
```

```
dd if=/tmp/p.bin of=/dev/nvme0n1 bs=4096 count=6 conv=fsync
```

```
dd if=/tmp/b.bin of=/dev/nvme0n1 bs=4096 seek=LBA count=5 conv=fsync
```

```
blockdev --rereadpt /dev/nvme0n1
```

This one takes a few minutes:

```
wget -O - http://172.16.42.2:8000/super.raw | dd of=/dev/nvme0n1p3 bs=1048576
```

```
wget -O /tmp/md.img http://172.16.42.2:8000/metadata.img
```

```
dd if=/tmp/md.img of=/dev/nvme0n1p2 bs=4096 conv=fsync
```

```
dd if=/dev/zero of=/dev/nvme0n1p4 bs=1048576 count=16 conv=fsync
```

```
sync
```

Done. You can close all windows.

> **Warning.** Only ever write to `nvme0n1` like above. Never write to `nvme0n2` up to `nvme0n7`. They hold the phone's own firmware.

**iPad mini 4:** in 5.1 run `sh start.sh linux-mini4`. In step 5 write to `asp0n1` instead of `nvme0n1` (size from `/sys/block/asp0n1/size` and partitions `asp0n1p2` and `asp0n1p3` and `asp0n1p4`). For DFU hold **Home + Power**.

## Start Android

Do this every time you want to use the phone. Then do the same DFU buttons as in step 5.1.

```
cd ~/iphone-android
```

**The first start** is without the GPU. It takes a few minutes. It also sets up the touchscreen and the camera and the battery and the GPU files. Keep Terminal open until it says `logs saved`.

| Device | First start |
| --- | --- |
| iPhone 8 | `sh start.sh` |
| iPhone 8 Plus | `sh start.sh android-plus` |
| iPhone X | `sh start.sh android-x` |
| iPad mini 4 | `sh start.sh android-mini4` |

**Every start after that** uses the GPU. Without the GPU the phone is slow and gets warm.

| Device | Start with the GPU |
| --- | --- |
| iPhone 8 | `sh start.sh android-gpu` |
| iPhone 8 Plus | `sh start.sh android-plus-gpu` |
| iPhone X | `sh start.sh android-x-gpu` |

If Android does not start with the GPU use the first start command. The GPU driver comes from [x-droid](https://github.com/martepato/x-droid). Vulkan still runs on the CPU.

**Power off and Restart** in the Android menu only stop Android. The phone then hangs on the last picture. To restart it use the start command and the DFU buttons.

**Flashlight:** swipe down from the top two times. Tap **Flashlight**. Touch and hold it for the brightness slider. **Camera:** open the Camera app. To switch between the rear and the front camera tap the three dots and then the camera icon. Photos are saved in the `Pictures` folder.

**iPhone X:** the camera and the flashlight are not tested yet. They are off until you run `sh steps/install-camera.sh` while Android runs. Then start again.

## Update

Run these one by one:

```
cd ~/iphone-android
```

```
git pull
```

If `git pull` says that your local changes would be overwritten run `git stash` and then `git pull` again.

```
sh steps/1-setup-mac.sh
```

```
sh steps/2-get-apple-files.sh
```

```
sh steps/3-build.sh
```

```
sh steps/update.sh
```

Then run `sh start.sh logs` once and do the DFU buttons. It copies the new files to the phone. Then do a first start again (see above).

## Start from another Mac

Use this when one Mac can build but cannot start the phone. Some Apple Silicon Macs fail at checkm8 with A11 phones. An older Intel Mac with macOS Big Sur can start the phone but cannot build. So build on the first Mac and start from the second one.

**On the Mac that builds.** Do steps 1 to 4 first. Then:

```
cd ~/iphone-android
```

```
sh steps/pack-start.sh
```

It makes `start-files.tar` (about 300 MB). For a first install (step 5) run `sh steps/pack-start.sh all` instead. That one is about 8 GB. A USB drive for it must be exFAT or APFS. FAT32 cannot hold it. Copy the file to the other Mac with AirDrop or a USB drive. Put it in Downloads.

**On the Mac that starts the phone.** Install Homebrew or MacPorts first like in step 1.1. On Big Sur use MacPorts. Then run these one by one:

```
xcode-select --install
```

```
git clone https://github.com/lkjhgcffo/iphone-android ~/iphone-android
```

```
cd ~/iphone-android
```

```
tar -xf ~/Downloads/start-files.tar
```

```
sh steps/1-setup-mac.sh start
```

Then start Android like in [Start Android](#start-android). For step 5 on this Mac use `sh tools/mkgpt.sh SIZE` instead of the `limactl` command in 5.4. After an update on the first Mac make a new `start-files.tar` and unpack it again.

If palera1n does not run on this Mac put the phone in DFU mode by hand first. Then run the start command. It skips palera1n when the phone is already in DFU mode.

### Build on macOS Big Sur (Intel)

Tested on an Intel MacBook Pro from 2014 with an iPhone 8 Plus. A first install (step 5) from it is not tested yet. Big Sur cannot run the newest Lima. So this way uses Lima 1.2.1 with QEMU and builds everything inside a Linux VM with the Linux steps. You need MacPorts and about 40 GB of free space. Run these one by one:

```
xcode-select --install
```

```
git clone https://github.com/lkjhgcffo/iphone-android ~/iphone-android
```

```
cd ~/iphone-android
```

```
sh steps/bigsur.sh setup
```

```
sh steps/bigsur.sh build
```

The build takes a few hours on an old Mac. Then start Android like in [Start Android](#start-android). For a first install (step 5) run `sh steps/bigsur.sh build all` and use `sh tools/mkgpt.sh SIZE` in 5.4. After an update run `sh steps/bigsur.sh build` again.

## Help

| Problem | What to do |
| --- | --- |
| DFU never shows up | Try another cable. USB-A to Lightning through an adapter works best. |
| Finder says the iPhone needs an update or restore | Press **Cancel**. Never press Update or Restore unless you want iOS back. |
| `the phone is still in recovery mode` | The kernel did not start. Hold side and volume down until the screen turns off. Then start again. If it happens again send the zip from `logs`. |
| Stuck after `DFU mode device disconnected` | Unplug the cable from the iPhone and plug it back in. |
| The screen shows a kernel panic | Take a photo and open an issue. |
| Android does not start | Run `sh start.sh logs` and do the DFU buttons. Open an issue and attach the zip it shows. |
| Touch does not work after two minutes | Run `sh steps/install-touch.sh` while Android runs. |
| No camera or flashlight | Run `sh steps/install-camera.sh` while Android runs. Then restart Android. |
| Battery always shows 85% | Run `sh steps/install-battery.sh` while Android runs. Then restart Android. |
| GPU start does not work | Run `sh steps/install-gpu.sh` while Android runs. Then start with the GPU again. |
| Step 4 stops with `curl: option : blank argument` | Google's download page did not answer this time. Run `sh steps/4-get-android.sh` again. |

Every start saves its logs in a zip file. Terminal shows its name at the end. The scripts hide your user name and MAC addresses and most Wi-Fi names in it. While Android runs `sh tools/getlogs.sh` saves logs at any time and `sh tools/phone.sh 'uptime'` runs a command on the phone over the cable.

## Linux (experimental)

> **Tested on a real computer and a real phone.** Linux Mint 22.3 on an x86_64 laptop: steps 1 to 4 and starting Android with the GPU. The build also works on Debian 13. Step 5 (the first install on the phone) was done once from Ubuntu but Android stopped at the logo because of a bug in this project. The bug is fixed. The install was not tried again since then. A Mac is still the main way. If you try Linux please open an issue with the logs zip. Also when it works.

### What you need

- **Linux Mint 22.3** or **Debian 13** on an **x86_64** computer.
- 4 GB of memory is enough. Step 3 takes about 1.5 hours on a slow laptop.
- About 25 GB of free space. A fresh build used 19 GB: 8 GB in `~/iphone-android` and 9 GB for the kernel in `~/.cache/iphone-android` and 2 GB for Rust. Set `IA_BUILD` to put the kernel somewhere else.
- Your Linux password. Starting the phone needs root for the USB device. `start.sh` asks for it through `sudo`.
- **arm64 Linux:** Google makes the Android NDK only for x86_64. So step 3 cannot build the GPU driver there. Everything else is the same.

### Install on Linux

Every gray box is one command. Run it in a terminal.

**L.1** Install the tools:

```
sudo apt-get install git python3 make gcc clang lld llvm curl unzip xxd perl rustup pkg-config flex bison bc libssl-dev libelf-dev libusb-1.0-0-dev cpio lz4 file e2fsprogs erofs-utils mkbootimg irecovery usbutils meson ninja-build python3-venv netcat-openbsd sudo zip iproute2 autoconf automake libtool libplist-dev gcc-aarch64-linux-gnu libc6-dev-arm64-cross
```

On an arm64 computer leave out the last two.

**L.2** Download this project:

```
git clone https://github.com/lkjhgcffo/iphone-android ~/iphone-android
```

```
cd ~/iphone-android
```

**L.3** Set up. It checks the tools and says which ones are missing. It downloads ipsw and palera1n and checks them. On Linux Mint the Meson and irecovery from apt are too old: it puts newer ones into `bin/` by itself. This takes a few minutes. The end says `setup done`.

```
sh steps/1-setup-linux.sh
```

**Steps 2 to 4** are the same as on the Mac:

```
sh steps/2-get-apple-files.sh
```

```
sh steps/3-build.sh
```

```
sh steps/4-get-android.sh
```

Step 2 ends with `apple files done`. Step 3 ends with `build done`. Step 4 asks once for your password and ends with `android done`. Step 3 also downloads the Android NDK r30 from Google (740 MB) into `ndk/`. The NDK comes under [Google's terms](https://developer.android.com/ndk/downloads). If you have NDK r30 already set `ANDROID_NDK` to its folder before step 3. For example `export ANDROID_NDK=~/Android/Sdk/ndk/30.0.16248370`.

**Step 5** is like on the Mac with these differences:

- **5.1** `start.sh` says `sudo may ask for your password`. Type your Linux password. Nothing shows while you type. Linux does not show the timer. Put the phone in DFU mode yourself when the terminal says `Waiting for devices`.
- **5.2** Your computer needs the address `172.16.42.2`. The small Linux on the phone gives it out by itself. NetworkManager takes it. If `python3 -m http.server` says `Cannot assign requested address` run `python3 tools/ip8.py hint` in `~/iphone-android`. It shows the commands to type.
- **5.3** `nc 172.16.42.1 23` is the same.
- **5.4** Run it without `limactl`:

```
sh tools/mkgpt.sh SIZE
```

### Start Android from Linux

```
cd ~/iphone-android
```

```
sh start.sh android-gpu
```

For the first start use `sh start.sh` like on the Mac. Then:

1. Type your Linux password if it asks.
2. Wait for `Waiting for devices`. Linux does not show a timer.
3. Hold **side + volume down** for 10 seconds.
4. Let go of **side**. Keep holding **volume down** for 10 more seconds.

The phone screen stays black. The terminal goes on by itself and ends with `Android is ready`. If the phone's USB network does not come up `start.sh` shows what to type. For example `sudo ip link set enx020000000002 up`.

### Update on Linux

The same as on the Mac but run `sh steps/1-setup-linux.sh` instead of `sh steps/1-setup-mac.sh`. `sh steps/update.sh` runs on your computer.

### Help on Linux

| Problem | What to do |
| --- | --- |
| `1-setup-linux.sh` says `missing:` | Install the packages it lists. The command from L.1 has them all. |
| `ensurepip is not available` or `missing: python3-venv` | `sudo apt-get install python3-venv` |
| `Waiting for devices` and nothing happens | Put the phone in DFU mode with the buttons. See [Start Android from Linux](#start-android-from-linux). |
| `no files found matching ^Firmware/dfu/iBSS` | Your irecovery is too old. Run `sh steps/1-setup-linux.sh` again. Then start again. The phone can stay in DFU mode. |
| `Android NDK not found` | On x86_64 step 3 downloads it. If you set `ANDROID_NDK` it must be the folder of NDK r30 with `toolchains` inside. On arm64 there is no NDK for Linux. |
| `sha256sum: WARNING: 1 computed checksum did NOT match` | The download is broken. Run the step again. It downloads again. |
| `Please run as root` | Start with `sh start.sh` and not `remoteboot.sh`. `start.sh` uses `sudo` for it. |
| The terminal shows `the phone is on USB but its network ... is not up` | Type the commands it shows. If NetworkManager takes it down again run the `nmcli` command it shows too. |
| DFU never shows up | `lsusb -d 05ac:1227` shows a phone in DFU mode. Try another USB port and cable. checkm8 does not work with every USB controller. |
| Files in `remote_boot` belong to root | `sudo chown -R $USER: remote_boot` |
| It worked or it did not work | Please open an issue with the logs zip. Linux needs testers. |

## Project layout

| Folder | What is inside |
| --- | --- |
| `start.sh` | Starts Android or Linux on the phone |
| `steps/` | The install steps |
| `boot/` | Boot settings and the m1n1 patch and the recovery ramdisk |
| `kernel/` | The Linux kernel patches and config |
| `android/` | Files added to Android: the `odm` partition and the boot fstab |
| `touch/` | The touchscreen driver for iPhone 8 and 8 Plus |
| `camera/` | The camera and flashlight driver and small patches for the Android camera files |
| `battery/` | A small patch that shows the real battery |
| `gpu/` | The GPU driver from x-droid and one patch for speed and for the camera on the GPU |
| `tools/` | Helper scripts |

The steps make these folders. They are not part of the project: `apple/` and `out/` and `mesa/` and `ndk/` and `logs/` and `m1n1/` and `remote_boot/`. On Linux the kernel build is in `~/.cache/iphone-android`.

## Credits

- [Orchard Linux](https://github.com/OrchardLinux) for the Linux kernel and m1n1 for Apple A-series chips
- [Hoolock Linux](https://github.com/HoolockLinux) for remote_boot and the recovery ramdisk
- [palera1n](https://github.com/palera1n/palera1n) for checkm8
- [Android Open Source Project](https://source.android.com) for Android
- [x-droid](https://github.com/martepato/x-droid) by martepato for the GPU driver: the kernel driver and the Mesa driver for the A11 GPU
- [Mesa](https://mesa3d.org) and [LineageOS](https://github.com/LineageOS/android_external_mesa) for the Mesa tree the GPU patches go on

## License

The kernel patch and `hx-touchd` are GPL-2.0 like the code they come from. Everything else here is GPL-2.0 too. The files in `gpu/` from x-droid keep their own licenses: the kernel driver is GPL-2.0-only OR MIT and the Mesa patches are MIT. See `gpu/README.md`. `boot/initramfs.gz` is the ramdisk from [HoolockRD](https://github.com/HoolockLinux/HoolockRD) commit 2dce746e1165ad81b23e354773c19795dbd6b328 without changes. It is GPL-3.0. It has [BusyBox](https://busybox.net) inside (GPL-2.0). Apple firmware is not included.
