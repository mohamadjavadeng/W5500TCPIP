# W5500TCPIP

Store files in an external SPI flash chip and get them back over Ethernet, using an STM32F407.

The board runs a small FTP server. You upload, list, download and delete files from your PC with `curl`, and they stay in the flash after power off.

```
PC (curl)  <-- Ethernet / FTP -->  W5500  <-- SPI1 -->  STM32F407  <-- SPI2 -->  W25Qxx flash (littleFS)
```

## Quick reference

The board's default address is `192.168.10.10`. Any user name and password are accepted.

| Task | Command (Windows PowerShell) |
|---|---|
| Check the connection | `ping 192.168.10.10` |
| Store a file | `curl.exe -u pc:1234 -T test.txt ftp://192.168.10.10/` |
| List stored files | `curl.exe -u pc:1234 ftp://192.168.10.10/` |
| Get a file back | `curl.exe -u pc:1234 -o back.txt ftp://192.168.10.10/test.txt` |
| Delete a file | `curl.exe -u pc:1234 -Q "DELE test.txt" ftp://192.168.10.10/` |

On Linux and macOS, use `curl` instead of `curl.exe`.

## Hardware

- STM32F407ZGT6 with a 25 MHz crystal
- W5500 Ethernet module
- W25Qxx SPI flash (the default configuration is for 4 MB, W25Q32)
- ST-Link programmer
- USB-to-serial adapter, 3.3 V (optional, for the log)

| Device | Signal | STM32 pin |
|---|---|---|
| W5500 (SPI1) | SCK | PA5 |
| | MISO | PA6 |
| | MOSI | PA7 |
| | CS | PA4 |
| | RST | PA3 |
| W25Qxx (SPI2) | SCK | PB13 |
| | MISO (DO) | PB14 |
| | MOSI (DI) | PB15 |
| | CS | PC4 |
| Serial (USART3) | TX | PB10 |
| | RX | PB11 |

## Build and program

You need CMake 3.22 or newer, Ninja and the `arm-none-eabi-gcc` toolchain. The STM32Cube extension for VS Code installs all three.

**1. Clone the repository.**

```powershell
git clone https://github.com/mohamadjavadeng/W5500TCPIP.git
cd W5500TCPIP
```

**2. Build.** In VS Code, select the `Debug` preset and press `F7`. In a terminal with the tools in `PATH`:

```powershell
cmake --preset Debug
cmake --build --preset Debug
```

Use `Release` instead of `Debug` for a smaller binary. The output is `build/Debug/W5500TCPIP.elf` or `build/Release/W5500TCPIP.elf`.

**3. Program the board** through the ST-Link with STM32CubeProgrammer:

```powershell
& "C:\Program Files\STMicroelectronics\STM32Cube\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe" -c port=SWD -w build\Debug\W5500TCPIP.elf -v -rst
```

`-w` writes the file, `-v` verifies it and `-rst` resets the board.

## First start

1. Set the PC's Ethernet adapter to IP `192.168.10.2`, mask `255.255.255.0`.
2. Connect the Ethernet cable. Until there is a link, the firmware keeps trying and the FTP server does not start.
3. Optional: open a serial terminal at 115200 baud, 8N1.
4. Power or reset the board. When it is ready, the log ends with:

```
FTP server started
2:Opened
2:Listen ok
```

An empty flash chip is formatted automatically at the first start. If the chip already contains data that littleFS cannot mount, the firmware stops and keeps the data. See [Erase the flash](#erase-the-flash).

## FTP commands in detail

### Store a file (PC to flash)

```powershell
curl.exe -u pc:1234 -T test.txt ftp://192.168.10.10/
```

To store it under another name, put the new name at the end of the address:

```powershell
curl.exe -u pc:1234 -T test.txt ftp://192.168.10.10/config.txt
```

A stored file with the same name is replaced. If the transfer fails, the incomplete file is deleted, and the old version is lost too.

### List the stored files

```powershell
curl.exe -u pc:1234 ftp://192.168.10.10/
```

The list always includes `test1.txt`, a test file that the firmware writes at every startup. The dates are not real because the project has no clock.

### Get a file back (flash to PC)

```powershell
curl.exe -u pc:1234 -o back.txt ftp://192.168.10.10/test.txt
```

`-o back.txt` is the name to save on the PC. Without it, `curl` prints the content in the terminal.

To check that the copy is identical to the original:

```powershell
fc.exe /b test.txt back.txt
```

### Delete a file

```powershell
curl.exe -u pc:1234 -Q "DELE test.txt" ftp://192.168.10.10/
```

`curl` then prints the list of remaining files. There is no undo.

### Supported FTP commands

This matters only if you use another FTP client or write your own.

| Commands | Status |
|---|---|
| `USER`, `PASS`, `QUIT`, `SYST`, `FEAT`, `TYPE`, `PWD` | Supported |
| `PASV`, `PORT` | Supported |
| `LIST`, `RETR`, `STOR`, `DELE`, `SIZE` | Supported |
| `CWD` | Only for `/` |
| `APPE` | Accepted, but replaces the file instead of appending |
| `MKD`, `RMD`, `NLST`, `MLSD`, rename, resume | Not supported |

## Serial command

The board can also list its files over USART3 (115200 8N1). Send these 5 bytes as raw hex, not as text:

```
AA 55 03 55 AA
```

It answers with one line for each entry. `.` and `..` are the folder entries of littleFS.

```
File: .
File: ..
File: test1.txt
```

From PowerShell, replacing `COM3` with your port:

```powershell
$p = New-Object System.IO.Ports.SerialPort COM3,115200
$p.Open()
$p.Write([byte[]](0xAA,0x55,0x03,0x55,0xAA), 0, 5)
Start-Sleep -Milliseconds 500
$p.ReadExisting()
$p.Close()
```

The firmware reads exactly 5 bytes at a time. If extra bytes were sent and the command gets no answer, reset the board and try again.

## Configuration

| Setting | Where | Default |
|---|---|---|
| IP, mask, gateway, DNS, MAC | `netInfo` in `Drivers/Ethernet_W550/wizchip_port.c` | `192.168.10.10` |
| DHCP | `USE_DHCP` in the same file | `0` (static IP) |
| Flash size | `block_count` in `cfg`, `Core/Src/main.c` | `1024` (4 MB) |

If you connect more than one board to the same network, give each one its own IP and MAC address.

With `USE_DHCP` set to `1`, the address is requested once at startup and printed in the log. The lease is not renewed.

Set `block_count` to match your chip:

| Chip | Size | `block_count` |
|---|---|---|
| W25Q16 | 2 MB | 512 |
| W25Q32 | 4 MB | 1024 |
| W25Q64 | 8 MB | 2048 |
| W25Q128 | 16 MB | 4096 |

If the chip already has files on it, the firmware does not start with a different `block_count`. Download your files first, then erase the flash.

### Erase the flash

You need this after changing `block_count`, or for a chip that contains other data.

> **Warning:** this deletes all files on the chip.

1. In `Core/Src/main.c`, set `FORMAT_IF_MOUNT_FAILS` to `1`.
2. Build, program and start the board once. The log shows `Formatting the flash..` and then `lfs mount successful!`.
3. Set it back to `0`, then build and program again. If you leave it at `1`, any failed mount erases your files.

The flash is formatted only if the mount fails. A working file system is not erased.

## Limits

- One PC at a time.
- No folders. All files are in the root.
- File names must be shorter than 90 characters.
- No real password check and no encryption. Use it only on a private network that you trust.

## Troubleshooting

| Problem | What to do |
|---|---|
| CMake says `CMakeCache.txt directory ... is different` | The project folder was moved. Delete the `build` folder and configure again. |
| Log repeats `Link is Down` | Connect the Ethernet cable. The board continues by itself. |
| `Error Communicating with W5500` | Check the W5500 power and the SPI1, CS and RST wires. |
| `Flash chip not found!` | Check the flash power and the SPI2 and CS wires, then reset the board. |
| `lfs fail to mount!`, then `Formatting the flash..` | Normal for a new chip. |
| `The flash can not be used!` | Check the wires and `block_count`. If the data is not needed, [erase the flash](#erase-the-flash). |
| `ping` gets no answer | Check the PC's IP address and mask, and the cable. |
| `curl` cannot connect, but `ping` works | Check that the log shows `2:Listen ok`. Close other FTP clients. |
| `552 Could not save file` | The flash is full or the connection was lost. |
| Files are damaged when the flash gets full | `block_count` is too big for your chip. |

## Project structure

| Path | Content |
|---|---|
| `Core/Src/main.c` | Startup, littleFS configuration, main loop, serial command |
| `Drivers/W25Qxx/` | W25Qxx flash driver |
| `Drivers/littleFs/` | littleFS file system |
| `Drivers/Ethernet_W550/` | W5500 driver, sockets, DHCP, DNS, network settings |
| `Drivers/Internet/FTPServer/` | FTP server, connected to littleFS |
| `Drivers/doc/send_file_pc_to_stm32.html` | Step-by-step guide to open in a browser |
| `W5500TCPIP.ioc` | STM32CubeMX project |

The other folders in `Drivers/Internet/` (MQTT, HTTP, SNMP, TFTP and others) are WIZnet libraries that are not part of the build.

## Credits

- [littleFS](https://github.com/littlefs-project/littlefs), BSD-3-Clause
- [WIZnet ioLibrary](https://github.com/Wiznet/ioLibrary_Driver)
- W5500 port based on work by ControllersTech
- STM32 HAL and CMSIS by STMicroelectronics and Arm

## License

The original code in this project is under the [MIT License](LICENSE). Third-party code, including the libraries listed above, keeps its own license and copyright.
