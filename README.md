Working space : github Codespace


# Network Supervisor Box


A small, reproducible Linux device built with Buildroot that watches a remote piece of equipment on your network. If the target stops responding, the box detects the outage, logs what happened, and attempts a controlled recovery — so you don’t have to drive to the site just to power-cycle a frozen camera, access point, or sensor gateway.

### System Architecture  : 
![alt text](doc/arch.svg)
### Supervisor State Machine :
![alt text](doc/machine.svg)


## Tools 
```text
make GNU Make 4.3
gcc (Ubuntu 13.3.0-6ubuntu2~24.04.1) 13.3.0
buildroot => old stable version  2026.08.x 

git version 2.56.0
QEMU emulator version 8.2.2 (Debian 1:8.2.2+ds-0ubuntu1.20)
Python 3.14.2
```
## Quick start : 
 ```text
sudo apt-get update && sudo apt-get install -y \
  build-essential git wget curl unzip rsync bc cpio file python3 \
  libncursesw5-dev gawk flex bison texinfo libssl-dev \
  libtool automake autoconf pkg-config gettext openssh-client \
  qemu-system-x86 qemu-utils screen

cd buildroot 

make 

./buildroot/output/images/start-qemu.sh
```

## HOW Package get call while building : 
```text
BR2_EXTERNAL set in .config
        ↓
Buildroot includes external.mk
        ↓
external.mk includes package/.../Config.in
        ↓
make menuconfig shows your package
        ↓
You enable it → BR2_PACKAGE_SUPERVISOR=y in .config
        ↓
Buildroot includes package/.../supervisor.mk
        ↓
supervisor.mk compiles + installs to output/target/
        ↓
output/target/ is packed into output/images/rootfs.ext4
        ↓
QEMU boots the image → your supervisor runs
```
