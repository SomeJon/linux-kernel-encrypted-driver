# Encrypted Linux Character Device Driver (LKM)
A Loadable Kernel Module (LKM) developed in C that implements a secure character device driver within the Linux Kernel. This project demonstrates low-level proficiency in kernel memory management, device file operations, and the IOCTL interface.

## 🛠️ Core Implementation
* **Kernel-Space Encryption:** Implements a stream-based XOR encryption/decryption algorithm applied to data during `read` and `write` operations.
* **Dynamic Kernel Memory:** Utilizes `kmalloc` and `kfree` to dynamically allocate device buffers based on module parameters (`size` and `count`) during initialization.
* **IOCTL Interface:** Provides a custom `ioctl` command (`IOCTL_XOR_KEY`) allowing user-space applications to configure 8-bit encryption keys dynamically.
* **Minor Number Multiplexing:** Supports multiple virtual device components by indexing kernel memory buffers via the device's **minor number**.



## 🛡️ Reliability & Safety
* **Secure Data Transfer:** Uses `copy_to_user` and `copy_from_user` to safely synchronize data between user and kernel space, preventing memory faults and unauthorized access.
* **Atomic File Operations:** Implements `open`, `release`, and `llseek` to manage file pointers and ensure proper resource cleanup upon device closure.
* **System Logging:** Integrated `printk` for real-time monitoring of device operations and error reporting via `dmesg`.



## 📂 File Manifest
- `os4mod.c`: Main driver logic and file operation dispatch table.
- `os4mod.h`: IOCTL definitions and Major Number (244) constants.
- `Makefile`: Standard Kbuild script for module compilation.
- `os4mod.sh`: Automation script for compiling, loading (`insmod`), and initializing the device environment.

## 🚀 How to Build & Load
1. Ensure you have the linux-headers for your current kernel installed.
2. Run the deployment script:
   ```bash
   sudo ./os4mod.sh <target_directory> <buffer_size> <device_count>
