# Lab 00: Hello World KR260

## **Objective**  
This lab will guide users through setting up a **Vivado-based hardware project** and compiling a **PetaLinux image** to test the operational status of the **Xilinx KR260 Kria Development Platform**. The goal is to ensure that the hardware is functional and provide a common starting ground for future labs.

---

## **0. Introduction**  

### **Overview of the KR260 Board and Its Capabilities**  
The **Xilinx KR260 Kria Development Platform** is designed for edge computing
applications, featuring a **Zynq UltraScale+ MPSoC** with embedded processing
and FPGA fabric. The board is optimized for **robotics, industrial automation,
and AI acceleration**, making it a powerful tool for hardware and software
co-design. Some key features include:  

- **Quad-core ARM Cortex-A53 CPU** 
- **Dual-core Cortex-R5F real-time processors**
- **Programmable FPGA fabric**
- **Multiple I/O interfaces**, including **USB 3.0, Ethernet, DisplayPort, and GPIOs**
- **Support for Xilinx Vitis AI**
- **Integration with PetaLinux and Vivado**

This board allows users to **design, prototype, and deploy** custom
hardware applications.

### **Purpose of This Lab in the Overall Project**  
The **Hello World Lab** serves as the **foundation** for the rest of the project by:
- **Ensuring that the KR260 board is fully functional**
- **Providing a standardized environment**
- **Introducing key Xilinx tools (Vivado & PetaLinux)**
- **Creating a baseline test image that boots from an SD card**

This lab is **critical** for setting up a
**repeatable and reliable development workflow**, ensuring that future hardware
and software modifications are built upon a working platform.

### **Expected Outcome After Completing This Lab**  
After completing this lab, the user will:  
- **Have a bootable KR260 image**
- **Successfully install, create, and configure a basic Vivado hardware project**
- **Compile a functional PetaLinux image and flash an SD card**
- **Verify that the board is operational via serial connection**
- **Be prepared for more advanced labs**

---

## **1. Hardware Setup**  
### **List of Required Hardware**  
To complete this lab, ensure you have the following hardware components:
- **KR260 Kria Development Board**
- **12V Power Supply (Xilinx-compatible, recommended 3A minimum)**
- **MicroSD Card (at least 16GB, Class 10 or better recommended)**
- **USB-UART Cable** (For serial console access, needs to be USB to Micro-B cable for Kria KV/KR260)
- **Ethernet Cable** (For network connectivity, optional but recommended)
- **Linux Host PC or Virtual Machine running**
    - **Ubuntu Linux 20.04.4-20.04.6, 22.04 and 22.04.1-22.04.3 LTS: 64-bit**
        - This is what all the labs will be tested with.


## **2. Linux Setup**

### **Virtual Machine**
If you are using a virtual machine like VM Ware or Virtual Box on windows you may need to 
do the following for performance gains on windows:

**These disable some security features of windows**
1. Disable `Hyper-V`
2. Disable `Credential/Device Guard`

**Note**
This is not required.

If using windows 10/11 pro you can also setup `WSL`
to do these labs and not take the performance hit.

**WSL**
If you are using WSL you will need to setup you `.wslconfig`
to use mirrored mode:
```
[wsl2]
networkingMode=mirrored
firewall=false
```

You will need to set this rules up
for the windows and hyper-v firewall:

```
Set-NetFirewallHyperVVMSetting -Name ((Get-NetFirewallHyperVVMCreator).VMCreatorId) -DefaultInboundAction Allow

New-NetFirewallRule -Name "TFTP Server" -Direction Inbound -Protocol UDP -LocalPort 69 -Action Allow
New-NetFirewallRule -Name "NFS-Server" -Direction Inbound -Protocol TCP -LocalPort 2049,111 -Action Allow
New-NetFirewallRule -Name "NFS-Server-UDP" -Direction Inbound -Protocol UDP -LocalPort 2049,111 -Action Allow
New-NetFirewallRule -Name "NFS-Mountd" -Direction Inbound -Protocol TCP -LocalPort 32767 -Action Allow
New-NetFirewallRule -Name "NFS-Lockd" -Direction Inbound -Protocol TCP -LocalPort 32768 -Action Allow

```

Lastly you will probably want to setup a way to use serial conenction
so you can use vivado in WSL to program the KR260.

I recommend this tool:
https://gitlab.com/alelec/wsl-usb-gui/-/releases

This is a GUI you can run to attach the correct device to WSL to see. Use the `.msi` release to install.


### **Setup Sudo**
You can check if you have sudo setup by:
```bash
sudo whoami
```
If setup correctly you should see the result `root`


1. **Quick Setup**
   Log in as root (you will need to know root's password)
   and run (replace `username` with your username):
   ```bash
   su
   apt update && apt install -y sudo
   usermod -aG sudo username
   ```

2. **Verify Access**
   Restart the system, then test:
   ```bash
   sudo whoami
   ```
   Should result in `root`


### **Installing and Configuring SSH Server**

1. **Install OpenSSH Server**
   ```bash
   sudo apt update
   sudo apt install openssh-server
   ```

2. **Verify SSH Service Status**
   ```bash
   sudo systemctl status ssh
   ```

3. **Configure SSH Server**
   Edit the SSH configuration file:
   ```bash
   sudo nano /etc/ssh/sshd_config
   ```
   Uncomment the following line:
   ```
   Port 22
   AddressFamily any
   ListenAddress 0.0.0.0
   PermitRootLogin yes
   ```

4. **Restart SSH Service**
   ```bash
   sudo systemctl restart ssh
   ```

### **Firewall Configuration**

1. **Allow SSH Through UFW**
   ```bash
   sudo ufw allow ssh
   sudo ufw enable
   ```

### **Testing SSH Connection**

1. **Get Your IP Address**
   ```bash
   ip addr show
   ```

2. **Test Local Connection**
   ```bash
   ssh username@localhost
   ```

### **Optional: Key-Based Authentication**

1. **Generate SSH Key Pair** (on client machine)
   ```bash
   ssh-keygen -t rsa -b 4096
   ```

2. **Copy Public Key to Server**
   ```bash
   ssh-copy-id username@server_ip
   ```

3. **Disable Password Authentication** (optional)
   Edit `/etc/ssh/sshd_config`:
   ```
   PasswordAuthentication no
   ```
   Then restart SSH:
   ```bash
   sudo systemctl restart ssh
   ```


5. **Troubleshooting**
   If you encounter issues:
   ```bash
   # Check if DISPLAY variable is set
   echo $DISPLAY
   
   # For better performance, try using -Y instead of -X
   ssh -Y username@hostname
   ```

## **3. Installing Vivado and PetaLinux**  

For these next steps you will need an account with AMD to proceed.


### **Using the Unified Installer on Ubuntu**

#### **Supported Versions**
- **Ubuntu 20.04.4 - 20.04.6 LTS (64-bit)**  
- **Ubuntu 22.04.1 - 22.04.3 LTS (64-bit)**  
- **Ubuntu 22.04.4 LTS (64-bit)** [link](https://old-releases.ubuntu.com/releases/22.04.4/)
    - You will want to use the desktop image.
    - SHA256SUM:
        `071d5a534c1a2d61d64c6599c47c992c778e08b054daecc2540d57929e4ab1fd`

#### **Required Packages**
Install the following packages to ensure compatibility with the Unified Installer:

```bash
   sudo dpkg --add-architecture i386
   sudo apt update
```

```bash
sudo apt install -y gawk make net-tools libncurses5-dev zlib1g-dev libssl-dev \
    flex bison libselinux1 gnupg wget xz-utils cpio libtinfo5 libstdc++6 \
    locales xterm autoconf libtool texinfo gcc-multilib build-essential \
    tofrodos iproute2 python3 python3-pip python3-pexpect diffstat chrpath \
    socat python3-pycryptodome python3-git python3-jinja2 python3-subunit \
    mesa-common-dev libegl1-mesa libsdl1.2-dev pylint xdg-utils qemu-user tftpd
```

```
sudo apt install -y gcc g++ make git autoconf automake libtool flex bison gawk libc6:i386 libstdc++6:i386 libgcc1:i386 libncurses5:i386 zlib1g:i386 zlib1g-dev libncurses5-dev libssl-dev libglib2.0-dev libsdl1.2-dev build-essential gcc-multilib tftp tftpd-hpa net-tools iproute2 wget socat dos2unix diffstat chrpath tar unzip gzip texinfo xterm xvfb
```

```
sudo apt install -y gcc g++ make git python3 python3-pip python3-pexpect python3-git python3-jinja2 python3-subunit chrpath diffstat patch texinfo wget tar unzip gzip bzip2 coreutils sed findutils cpio file bc time socat libsdl1.2-dev libssl-dev build-essential gcc-multilib gawk curl
```

#### **Permissions**
You may need root/sudo permissions to perform some of these steps...


#### **Steps**
1. **Create /opt/Xilinx**

    1. **Create the Directory**  
    Run the following command to create the `/opt/Xilinx` directory:
        ```bash
        sudo mkdir -p /opt/Xilinx
        ```

    2. **Change Ownership**  
        Replace `your_username` with your actual Linux username:
        ```bash
        sudo chown -R your_username:your_username /opt/Xilinx
        ```

    3. **Verify Ownership**  
    Confirm that the directory is now owned by your user:
        ```bash
        ls -ld /opt/Xilinx
        ```
    You should see an output similar to this:
        ```
        drwxr-xr-x 2 your_username your_username 4096 Feb 5 12:34 /opt/Xilinx
        ```

    4. **Grant Full Permissions (Optional)**  
    If you want the user to have full permissions to read, write, and execute:
        ```bash
        chmod -R u+rwx /opt/Xilinx
        ```
        This ensures unrestricted access for the owner.

2. **Download the Unified Installer**  
   Visit the [Xilinx Downloads Page](https://www.xilinx.com/support/download.html) and download the **Unified Installer** for version 2024.1 and linux.

3. **Run the Installer**  
   Navigate to the downloaded installer file and execute it:
   ```bash
   chmod +x FPGAs_AdaptiveSoCs_Unified_2024.1*.run
   ./FPGAs_AdaptiveSoCs_Unified_2024.1*.run
   ```

4. **Activate Your Xilinx Account**  
   Log in or create a
   [Xilinx account](https://www.xilinx.com/member/registration.html).



5. **Follow Installation Prompts**  
    Do not use 2024.2 or some of the labs will not work.

    1. Select **Vivado** for product to install first.  
    2. Select the **Vivado ML Standard Edition**
    3. Select:
         ``` 
            ## Design Tools
            - [x] Vivado Design Suite
                - [x] Vivado
                - [x] Vitis HLS
                - [ ] Vitis Networking P4
            - [x] Vitis Model Composer (Toolbox for MATLAB and Simulink. Includes the functionality of System Generator for DSP)
            - [ ] Vitis Embedded Development
            - [ ] Power Design Manager (PDM)
            - [x] DocNav

            ## Devices
            - [x] Install Devices for Kria SOMs and Starter Kits
            - **Production Devices**
                - [x] SoCs
                - [ ] 7 Series *(limited support)*
                - [ ] UltraScale *(limited support)*
                - [x] UltraScale+ *(limited support)*
                - [ ] Versal ACAP
            - [ ] Engineering Sample Devices

            ## Installation Options
            - [ ] Cable Drivers are not installed on Linux. Please follow the instructions in **UG973** to install Linux cable drivers.
         ```
    4. Agree to the licensing

    5. Specify the installation directories (e.g., `/opt/Xilinx`).

    6. Allow the installer to download and install. Open a terminal afterwards
    and confirm you can excute the following so you can open Vivado using the
    command `vivado`. Open up `~/.bashrc` and add the following line at the
    bottom of the file

        ```
        export PATH=/opt/Xilinx/Vivado/2024.1/bin:$PATH
        ```

        Then open a new terminal window and run the command `~/$ vivado`


    7. Relaunch the Unified installer

    8. Select **PetaLinux** instead of Vivado

    9. Select **PetaLinux All Platforms**

    10. Agree to the licensing

    11. Specify the installation directories (e.g., `/opt/Xilinx`).

    12. Let the Installer Run.

    13. Create a script in the `/opt/Xilinx/PetaLinux/2024.1/tool` with the
    following command and name it `startPetaLinux2024_1.sh`.
        ```
        #!/bin/bash
        source /opt/Xilinx/PetaLinux/2024.1/tool/settings.sh
        bash
        ```

        Then perform `chmod +x startPetaLinux2024_1.sh`

    14. Add `export PATH=/opt/Xilinx/PetaLinux/2024.1/tool:$PATH` to the bottom
    of `~/.bashrc`. Then open a new terminal and `cd ~` if you already are not
    there and try the command `startPetaLinux2024_1.sh`. This should start
    `PetaLinux` and spawn you into a new bash shell. Once you are done with
    `PetaLinux` simple use the command `exit` to clean up the shell or close the
    terminal.

    15. update /bin/sh to use /bin/bash as the default shell
    ```
    sudo dpkg-reconfigure dash
    ```
    Select `No` to use `/bin/bash` as the default shell.

---
## **4. BSP Setup**  

1. Obtain the [Kria KR260 Starter Kit BSP](https://www.xilinx.com/support/download/index.html/content/xilinx/en/downloadNav/embedded-design-tools/2024-1.html)
make sure it is the 2024.1 version and it should be located in the
**Kria K26 Starter Kits Board Support Package** section of the webpage.

2. Create a folder called `PetaLinuxBSPs` in `/opt/Xilinx` and place the BSP in
the folder and rename it to `kr260-xilinx-2024_1.bsp`.

- Creating a new **PetaLinux project**  

1. Make a new folder in `/opt/Xilinx` called `Projects` and then
`cd /opt/Xilinx/Projects`

2. Now start `PetaLinux` via the `startPetaLinux2024_1.sh` command we
introduced.

3. Initialize a new project using the `petalinux-create` command
    ```
    petalinux-create project -n KR260_BasePetaLinux \
            -s /opt/Xilinx/PetaLinuxBSPs/kr260-xilinx-2024_1.bsp
    ```
    Then wait for the project to setup

4. Then type `exit` to exit the PetaLinux shell.

---

## **5. Vivado Base Hardware Project**
- Starting a new **Vivado project** for KR260

    1. Start up `vivado` with the BSP project and then select using the command line
    ```
    vivado /opt/Xilinx/Projects/KR260_BasePetaLinux/hardware/xilinx-kr260-starterkit-2024.1/kr260_starter_kit.xpr
    ```
    2. Under the `Flow Navigator` select `Generate Bitstream` at the bottom.

   <img src="png/00/ProjectManagerCreateBlockDesign.png" alt="Alt Text" width="250">

    3. Hit `Yes` on the `Synthesis is Out of Date` window. Select how
    many cpu threads you want to use in `Number of jobs`. Then hit `OK`, depending
    on your computer this may take a while to do.

    4. When you see `Bitstream Generation Completed` just select `OK`

    5. Now do the following on the top toolbar in `vivado`:
        ```
            File -> Export -> Export Hardware
        ```

    Hit `Next` on the `Export Hardware Platform` window. Select
    `Include bitstream` and `Next`. Change the default name  to `KR260_BaseDesign`
    and export path and hit `Next` and then `Finish`.

    6. Exit out of `vivado` once the exporting process window closes.

---

## **6. PetaLinux Generation**
1. cd into `/opt/Xilinx/Projects/KR260_BasePetaLinux` and then run
    ```
    petalinux-config --get-hw-description=./hardware/xilinx-kr260-starterkit-2024.1/KR260_BaseDesign.xsa
    ```
    Just save and exit for now.

2. Run the following commands for now, this may take a while per command.

    ```
    petalinux-build
    petalinux-package boot --fsbl images/linux/zynqmp_fsbl.elf \
        --u-boot images/linux/u-boot.elf --pmufw images/linux/pmufw.elf \
        --fpga images/linux/system.bit --force
    petalinux-package --wic
    ```

---

## **7. Writing the Image to an SD Card**  
1. Download and install Balena Etcher from [https://www.balena.io/etcher/](https://www.balena.io/etcher/).

2. Insert your SD card into your computer.

3. Open Balena Etcher and select the `.wic` image file generated from the previous step.
   It should be `/opt/Xilinx/Projects/KR260_BasePetaLinux/images/linux/petalinux-sdimage.wic`

4. Select the target SD card.

5. Click "Flash!" to start the process. This may take a while.

6. Once the flashing and verification process is complete, safely eject the
   SD card from your computer.

7. Insert the SD card into the KR260 board.

8. Power on the board and verify the serial output to ensure the system boots correctly.
   You should see output on `/dev/ttyUSB1`. You can use the command
   `screen /dev/ttyUSB1 115200` to view the output.
   Use ctrl-a and then k to exit.

9. Login to the board using the username `petalinux' and set the password.


10. To check the version information of your system, run:
    ```bash
    uname -a
    ```
    This will display the Linux kernel version.

---

## **8. Setting up a xmutil/ssh server**
1. Back in your petalinux project you are going to need to add xmutil
   ```bash
   petalinux-config -c rootfs
   ```

   Once inside the rootfs menu/tui navigate to the following and enable/save
   ```
   filesystem packages -> libs -> xrt:
                                    [x] xrt
                                    [x] xrt-dev
   Petalinux Package Groups -> packagegroup-petalinux-utils:
                                    [x] packagegroup-petalinux-utils
                                    [x] packagegroup-petalinux-utils-dev
   save and exit   
   ```

2. Then we are going to setup a static IP
   ```bash
   petalinux-config
   ```
   `Subysystem Hardware Settings -> Ethernet Settings`
   ```
   Primary Ethernet (psu_ethernet_1)
   [*] Randomise MAC Address
   [ ] Obtain IP address automatically (This needs to be unchecked)
   ```
   Set the following
   ```
   (192.168.2.20) Static IP address
   (255.255.255.0) Static IP netmask
   (0.0.0.0) Static IP gateway
   save and exit
   ```

3. Rebuild, flash the sd card, and boot the board/login.

4. Once in the serial terminal we will need to check a few things
   The following command should be avaliable now
   ```
   sudo xmutil -h
   ```
   This should show that the `xmutil` binary is avaliable

   Now plug in your ethernet from the host pc into the KR260
   We will come back to this after the next few steps...


## **9. Setting up a TFTP/Static IP server**  

### **Installing and Configuring TFTP Server**

1. **Install Required Packages**
   ```bash
   sudo apt update
   sudo apt install tftpd-hpa
   ```

2. **Configure TFTP Server**
   Edit the TFTP configuration file:
   ```bash
   sudo nano /etc/default/tftpd-hpa
   ```
   
   Add/modify these settings:
   ```
   TFTP_USERNAME="tftp"
   TFTP_DIRECTORY="/srv/tftp"
   TFTP_ADDRESS=":69"
   TFTP_OPTIONS="--secure"
   ```

3. **Create and Set Permissions for TFTP Directory**
   ```bash
   sudo mkdir -p /srv/tftp
   sudo chown -R tftp:tftp /srv/tftp
   sudo chmod -R 777 /srv/tftp
   ```

4. **Restart TFTP Service**
   ```bash
   sudo systemctl restart tftpd-hpa
   sudo systemctl status tftpd-hpa
   ```

### **Testing TFTP Server**

1. **Install TFTP Client**
   ```bash
   sudo apt install tftp
   ```

2. **Create Test File**
   ```bash
   echo "TFTP Test" | sudo tee /srv/tftp/test.txt
   ```

3. **Test TFTP Connection**
   ```bash
   tftp localhost
   tftp> get test.txt
   tftp> quit
   ```

### **Binding TFTP Server to a Specific Ethernet Adapter**

To bind the TFTP server to a specific ethernet/network adapter, follow these steps:

1. **Identify the Network Adapter**
   First, identify the network adapter you want to bind the TFTP server to. You can list all network interfaces using:
   ```bash
   ip link show
   ```
   Note the name of the network adapter (e.g., `eth0`).

2. **Assign a Static IP Address to the Network Adapter**
   Edit the network configuration file to assign a static IP address to the network adapter. For example, if you are using `netplan`:
   ```bash
   sudo nano /etc/netplan/01-netcfg.yaml
   ```
   Add the following configuration (replace `eth0` with your network adapter name and `192.168.2.10/24` with your desired IP address):
   ```yaml
   network:
     version: 2
     ethernets:
       eth0:
         dhcp4: no
         addresses:
           - 192.168.2.10/24
   ```
   Apply the configuration:
   ```bash
   sudo netplan apply
   ```

3. **Update TFTP Server Configuration**
   Edit the TFTP configuration file to bind it to the specific IP address of the network adapter:
   ```bash
   sudo nano /etc/default/tftpd-hpa
   ```
   Modify the `TFTP_ADDRESS` setting to include the IP address:
   ```
   TFTP_USERNAME="tftp"
   TFTP_DIRECTORY="/srv/tftp"
   TFTP_ADDRESS="192.168.2.10:69"
   TFTP_OPTIONS="--secure"
   ```

4. **Restart TFTP Service**
   Restart the TFTP service to apply the changes:
   ```bash
   sudo systemctl restart tftpd-hpa
   sudo systemctl status tftpd-hpa
   ```

5. **Verify the Configuration**
   Ensure that the TFTP server is bound to the correct IP address and is listening on port 69:
   ```bash
   sudo netstat -tulnp | grep tftpd
   ```

6. **Ping the KR260**
   On the host use the following command to confirm you can reach the KR260
   ```bash
      ping -c 5 192.168.2.20
   ```
   this should show 5 packets being transmitted

   Now on the KR260 use the same command but to ping the host PC
   ```bash
      ping -c 5 192.168.2.10
   ```

   This Should confirm that the networking between the board is working correctly.
   If you unplug the adapter from the Host PC you may need to resetup the IP steps. I recommend
   creating a script to do this for you. See tools in the root of the repo as an example.

---

## **10. SSHing into the KR260 and SCP a file over the network**

1. **Check SSH Server Status on KR260**

   After booting the KR260, check if the SSH server is running:
   ```bash
   systemctl status sshd
   ```
   
   If you see "Active: inactive (dead)" in the output, the SSH server is installed but not running.

   **Note:** The SSH server may not start automatically on boot if the KR260 is not connected to the
               host PC or if there is no network connection detected. This is a common issue - always
               check the SSH service status after booting.

2. **Start the SSH Server (if needed)**

   If the SSH server is not running, start it with:
   ```bash
   sudo systemctl start sshd
   ```

   Then verify it's running:
   ```bash
   systemctl status sshd
   ```
   
   You should now see "Active: active (running)" in the output.

3. **Enable SSH Server to Start on Boot**

   To ensure the SSH server starts automatically when the KR260 boots:
   ```bash
   sudo systemctl enable sshd
   ```

4. **Verify SSH Connectivity**

   Check that the SSH server is listening on port 22:
   ```bash
   netstat -tuln | grep 22
   ```
   
   You should see output indicating that port 22 is in the LISTEN state.

5. **SSH into the KR260 from Host Computer**

   From your host computer, connect to the KR260 using SSH:
   ```bash
   ssh petalinux@192.168.2.20
   ```
   You will be asked about a fingerprint just say yes, if you get an error about
   finger prints mismatch do the recommended removal of the old fingerprint.
   This will happen between labs since we are creating brand new petalinux images

   You'll be prompted for the password you set for the petalinux user.

   After successful login, verify you're on the KR260 by checking the system information:
   ```bash
   uname -a
   ```
   This should display the Linux kernel version and other system details, confirming you are connected to the KR260.

   Use the `exit` command to close the session/connection

6. **Transfer Files using SCP**

   Let's create a simple text file on your host computer and transfer it to the KR260:

   On your host computer, create a hello world text file:
   ```bash
   echo "Hello from the host computer!" > hello_world.txt
   ```

   Transfer this file to the KR260:
   ```bash
   scp hello_world.txt petalinux@192.168.2.20:~/
   ```

   Now SSH into the KR260 and verify the file was transferred:
   ```bash
   ssh petalinux@192.168.2.20
   cat ~/hello_world.txt
   ```
   
   You should see the message: "Hello from the host computer!"

   To transfer a file from the KR260 to your host computer, first create a file on the KR260:
   ```bash
   # On the KR260
   echo "Hello from the KR260!" > kr260_hello.txt
   ```

   Then, from your host computer, download the file:
   ```bash
   # On your host computer
   scp petalinux@192.168.2.20:~/kr260_hello.txt ./
   cat kr260_hello.txt
   ```

   You should see the message: "Hello from the KR260!"

7. **Troubleshooting SSH Connection Issues**

   If you cannot connect to the KR260 via SSH:
   
   * Verify network connectivity with ping:
     ```bash
     ping -c 5 192.168.2.20
     ```
   
   * Check that both devices have the correct static IP configurations
   
   * On the KR260, check SSH logs for errors:
     ```bash
     sudo journalctl -u sshd
     ```
   
   * Verify that no firewall rules are blocking port 22

## **11. Setting up a NFS server to use on KR-260**  

1. **Install NFS Server**
   Install the NFS server package on your system:
   ```bash
   sudo apt update
   sudo apt install nfs-kernel-server
   ```

2. **Create a Shared Directory**
   Create a directory that you want to share over the network. For example:
   ```bash
   sudo mkdir -p /srv/nfs/shared
   sudo chown nobody:nogroup /srv/nfs/shared
   sudo chmod 777 /srv/nfs/shared
   ```

3. **Configure NFS Exports**
   Edit the NFS exports file to include the directory you want to share:
   ```bash
   sudo nano /etc/exports
   ```
   Add the following line to share the directory with localhost:
   ```
   /srv/nfs/shared localhost(rw,sync,no_subtree_check)
   ```

4. **Export the Shared Directory**
   Apply the export configuration:
   ```bash
   sudo exportfs -a
   ```

5. **Verify the NFS Server**
   Ensure that the NFS server is running and the shared directory is available:
   ```bash
   sudo exportfs -v
   ```

6. **Restart NFS Service**
   Restart the NFS service to apply the changes:
   ```bash
   sudo systemctl restart nfs-kernel-server
   sudo systemctl status nfs-kernel-server
   ```

7. **Test Mount the NFS Share on Localhost**
   On the local machine, install the NFS client package:
   ```bash
   sudo apt update
   sudo apt install nfs-common
   ```
   Create a test subfolder and a test file in the shared directory:
   ```bash
   sudo mkdir -p /srv/nfs/shared/test
   echo "This is a test file." | sudo tee /srv/nfs/shared/test/testfile.txt
   ```
   On the same machine, create a mount point and mount the NFS share using localhost:
   ```bash
   sudo mkdir -p /mnt/nfs/shared
   sudo mount -t nfs localhost:/srv/nfs/shared/test /mnt/nfs/shared
   ```
   Ensure that the NFS share is mounted correctly on localhost:
   ```bash
   df -h | grep nfs
   ```
   Now see if the test file is present and read it:
   ```bash
   cat /mnt/nfs/shared/test/testfile.txt
   ```
   To allow writing to the NFS share by anyone, ensure the permissions are set correctly on the shared directory:
   ```bash
   sudo chmod 777 /srv/nfs/shared/test
   ```
   Now write a test file to the mount point:
   ```bash
   echo "This is a test write file." | sudo tee /mnt/nfs/shared/client_test.txt
   ```
   Now read the test file from the actual shared directory:
   ```bash
   cat /srv/nfs/shared/test/client_test.txt
   ```
    Now unmount the NFS share:
   ```bash
   sudo umount /mnt/nfs/shared
   ```
   Remove the test directory:
   ```bash
   sudo rm -rf /srv/nfs/shared/test
   ```
   Add a directory call `petalinux-nfs` to the shared directory:
   ```bash
   sudo mkdir -p /srv/nfs/shared/petalinux-nfs
   ```

8. **Update NFS Exports for Network Access**
   To allow access from a specific network address, edit the NFS exports file again:
   ```bash
   sudo nano /etc/exports
   ```
   Change the line to replace `localhost` with the network address `192.168.2.10`:
   ```
   /srv/nfs/shared 192.168.2.10(rw,sync,no_subtree_check,no_root_squash,insecure)
   ```

9. **Re-export the Shared Directory**
   Apply the updated export configuration:
   ```bash
   sudo exportfs -ra
   ```


## **12. Setting up the KR260 to use the NFS server and TFTP server**  

1. Start up `PetaLinux` and then run the following commands in the

   KR260_BaseDesign project directory:
   ```bash
   petalinux-config
   ```
   `Subysystem Hardware Settings -> Ethernet Settings`
   ```
   Primary Ethernet (psu_ethernet_1)
   Obtain IP Address Automatically -> No
   IP Address -> 192.168.2.20
   Subnet Mask -> 255.255.255.0
   Gateway IP Address -> 0.0.0.0
   save
   ```

2. Then we need to give the correct bootargs for the linux kernel
   `DTG Settings --> Kernel Bootargs` 
   ```
   [ ] Generate boot args automatically (turn this off)
   ```
   
   Then copy paste this line to the `() user set kernel bootargs`
   ```
   earlycon console=ttyPS1,115200 root=/dev/nfs nfsroot=192.168.2.10:/srv/nfs/shared/petalinux-nfs,port=2049,nfsvers=3,tcp ip=192.168.2.20:192.168.2.10:0.0.0.0:255.255.255.0::eth1:off rw
   ```

3. Back to the root menu
   `Image Packaging Configuration` and then set the following up
   ```
   Root filesystem type -> NFS
   (/srv/nfs/shared/petalinux-nfs) Location of NFS root directory
   (192.168.2.10) NFS server IP address
   [*] Copy final images to tftpboot selected
   (/srv/tftp) tftpboot directory
   save and exit
   ```


4. `petalinux-config -c kernel`

   select:
   `File Systems -> Network File Systems -> [*] Root Filesystem on NFS`
   
   and then save and exit

5. `petalinux-config -c u-boot`

   `Networking Support`
   ```
   [*] Use serverip env var for tftp, not bootp
   [*] Set a default `gateway` value in the environment
         (0.0.0.0) Value of the default `gateway` value in the environment
   [*] Set a default `ipaddr` value in the environment
         (192.168.2.20) Value of the default `ipaddr` value in the environment
   [*] Set a default `netmask` value in the environment
         (255.255.255.0) Value of the default `netmask` value in the environment
   [*] Set a default `rootpath` value in the environment
         (/srv/nfs/shared/petalinux-nfs) Value of the default `rootpath` value in the environment
   [*] Set a default `serverip` value in the environment
         (192.168.2.10) Value of the default `serverip` value in the environment
   ```
   
   We now need to set the filename for the kernel image. Go back to the root menu and then to 
   `Environment`
   ```
   [*] Add a `bootfile` environment variable
   (image.ub) `bootfile` environment variable value
   ```

   Then Save and exit the menuconfig tui

6. Run the following commands for now, this may take a while per command.

    ```
    petalinux-build
    petalinux-package boot --fsbl images/linux/zynqmp_fsbl.elf \
        --u-boot images/linux/u-boot.elf --pmufw images/linux/pmufw.elf \
        --fpga images/linux/system.bit --force
    ```

   if you encounter a error:
   ```
   [ERROR] module 'plnx_vars' has no attribute 'CopyDir'
   ```
   You need to patch the petalinux script like such
   On line 149 replace of `/opt/Xilinx/PetaLinux/2024.1/tool/scripts/petalinux-build`:
   ```
   plnx_vars.CopyDir(plnx_vars.BuildImagesDir.format(proot), tftp_dir)
   ```
   with
   ```
   plnx_utils.CopyDir(plnx_vars.BuildImagesDir.format(proot), tftp_dir)
   ```

   The other error you may encounter might be something like `cannot copy files to tftp dir`
   simply perform a ownership change `chown -R $USER:$USER /srv/tftp`


   Then rebuid

   Do not flash the new firmware yet....

   we need to move the rootfs to out nfs directory
   ```
   sudo tar --same-owner -xzf /srv/tftp/rootfs.tar.gz -C /srv/nfs/shared/petalinux-nfs/
   ```

   We now need to copy over the BOOT.bin that was generated and flash it using the xmutil
   tool

   So now copy the boot.bin to the kr260
   ```
   scp /srv/tftp/BOOT.BIN petalinux@192.168.2.20:~/
   ```

   Now on the device side using the serial connection:
   ```
   sudo xmutil bootfw_update -i /home/petalinux/BOOT.BIN
   ```

   Turn off the device and remove the SD card.
   Power on the device without the SD card and interrupt the boot process
   by spamming a key
   
   then in the u-boot command line use the following commands to
   have the device automatically boot via tftp boot   

   ```
   setenv bootcmd "tftpboot ${loadaddr} image.ub; tftpboot ${fdt_addr_r} system.dtb; bootm ${loadaddr} - ${fdt_addr_r}"
   saveenv
   run bootcmd
   ```

   relogin into the device and use this command:
   ```
   sudo xmutil bootfw_update -v
   ```


## **13. Confirm NFS is Working**

While logged into the device use the command `touch` to create an empty file
```
touch ~/temp.txt
```

and then check this file shows up on the host/server side by using `ls`
```
ls -lh /srv/nfs/shared/petalinux-nfs/home/petalinux/
total 0
-rw-r--r-- 1 msi-debian msi-debian 0 Mar 16 01:41 temp.txt
```

This should confirm that the device is mounted correctly

## **Download**  
[**Download Lab 00: Hello World KR260 Outline**](./Lab_00_Hello_World_KR260.md)
[**Vivado Unified Installer**]()