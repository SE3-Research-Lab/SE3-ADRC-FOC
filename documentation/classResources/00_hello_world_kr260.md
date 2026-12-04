# Lab 00: Hello World KR260

## **Objective**  
This lab will guide users through creating a simple "Hello World" example for the **Xilinx KR260 Kria Development Platform** with both hardware and software components. You will first copy the base PetaLinux project from the setup lab, then modify its hardware design to make an LED flash using the FPGA fabric in Vivado, and finally create a hello world application using petalinux.

---

## **0. Introduction**  

### **Purpose of This Lab**
The **Hello World Lab** serves as your first practical exercise with the KR260 board, demonstrating:
- **How to copy and modify an existing PetaLinux project**
- **How to implement custom logic for LED control in FPGA fabric**
- **How to build a PetaLinux application to interact with hardware**
- **The workflow between hardware and software co-design**

This lab builds on the setup work completed in the previous lab, using the base PetaLinux project you've already created.

### **Expected Outcome After Completing This Lab**  
After completing this lab, you will:  
- **Create a copy of the base PetaLinux project**
- **Have a functional LED blinking design implemented in FPGA fabric**
- **Create a custom PetaLinux application to control the LED**
- **Understand the workflow between Vivado hardware design and PetaLinux software development**
- **Be prepared for more advanced hardware-software integration labs**

---

## **1. Prerequisites**  
Before beginning this lab, ensure you have:
- **Completed the setup_tools_lab.md lab**
- **Created the base KR260_BasePetaLinux project**
- **Verified the KR260 board is operational with the base project**
- **Basic understanding of VHDL and C programming**

---

## **Part I: Project Setup - Creating a Copy of the Base Project**

### **1. Copy the Base PetaLinux Project**

1. **Start the PetaLinux Environment**
   ```bash
   startPetaLinux2024_1.sh
   ```

2. **Navigate to the Base Project Directory and Clean It**
   You will want to clean up the project you want to copy first. You
   want to do this to reduce the total size of the copy and manage your system's
   disk usage. These project can take up a lot of space and use up a disk very quickly
   if not managed properly.
   
   ```bash
   cd /opt/Xilinx/Projects/KR260_BasePetaLinux
   
   petalinux-build -x cleansstate
   petalinux-build -x cleanall
   petalinux-build -x mrproper

   cd /opt/Xilinx/Projects
   ```

3. **Create a Copy of the Base PetaLinux Project**
   Create a copy of the project with a new name
   ```bash
   cp -r KR260_BasePetaLinux KR260_HelloWorld
   ```
   
   Change to the new project directory
   ```bash
   cd KR260_HelloWorld
   ```

4. **Verify the Copy Was Successful**
   ```bash
   ls -la
   ```
   You should see the directory structure of a PetaLinux project

5. **Verify By Building**
   Now do a build using the new project directory. Just include the old `.xsa` for now.
   ```
   petalinux-config --get-hw-description=./hardware/xilinx-kr260-starterkit-2024.1/KR260_BaseDesign.xsa
   ```
   Save and exit.

   Then Build:
   ```
   petalinux-build
   ```

---

## **Part II: Hardware Hello World - Flashing LED in FPGA Fabric**

### **1. Modify the Hardware Design**

1. **Start Vivado and Open the Base Project**
   ```bash
      vivado /opt/Xilinx/Projects/KR260_HellWorld/hardware/xilinx-kr260-starterkit-2024.1/kr260_starter_kit.xpr
   ```

2. **Switch Project to VHDL from Verilog**
   `Tools -> Settings`
   Then in `Project Settings: General` tab change `Target Language` to `VHDL`
   Save/Apply Settings to Project

3. **Open up the existing Block Design**
   Under the `Flow Navigator` in the `Ip Integrator` select `Open Block Design`

### **2. Create the LED Blinker Module**

1. **Add a New VHDL Module**
   - Select "File" → "Add Sources"
   - Choose "Add or create design sources" and click "Next"
   - Click "Create File", select "VHDL", and name it "led_blinker"
   - Click "OK" then "Finish"
   - Define the module interfaces:
     - Input: clk (clock)
     - Input: reset (active high reset)
     - Output: led_out (LED output)

   Select Ok when Finished setting Ports   

2. **Implement the LED Blinker Logic**
   Edit the led_blinker.vhd file with the following code:

```vhdl
library IEEE;
use IEEE.STD_LOGIC_1164.ALL;
use IEEE.NUMERIC_STD.ALL;

entity led_blinker is
    Port ( 
        clk     : in STD_LOGIC;
        reset   : in STD_LOGIC;
        led_out : out STD_LOGIC
    );
end led_blinker;

architecture Behavioral of led_blinker is
    -- 100 MHz clock input, create a counter to divide down to ~1 Hz
    -- For a 100MHz clock, we need a 27-bit counter to get close to 1Hz
    -- 2^27 = 134,217,728 cycles ≈ 1.34 seconds at 100MHz
    signal counter : unsigned(26 downto 0) := "000000000000000000000000000";
    signal led_state : std_logic := '0';
begin
    process(clk)
    begin
        if rising_edge(clk) then
            if reset = '1' then
                counter <= "000000000000000000000000000";
                led_state <= '0';
            else
                counter <= counter + 1;
                -- Toggle LED when counter reaches maximum value
                if counter = "111111111111111111111111111" then
                    led_state <= not led_state;
                    counter <= "000000000000000000000000000";
                end if;
            end if;
        end if;
    end process;
    
    led_out <= led_state;
end Behavioral;
```

### **3. Integrate the LED Blinker into the Block Design**

1. **Add the LED Blinker to the Block Design**
   - Return to your block design
   - Right click in the diagram window and select `Add Module`
   - Select "led_blinker" from Project Sources
   
2. **Add a Port**
   - Right click in the diagram window and select `Create Port`
   - Name the Port `led_out`
   - Direction `Output`
   - Type `Other`

   Select Ok

3. **Connect the Blocks**
   - Connect the `pl_clk0` from the Zynq MPSoC to the clk input of the `led_blinker`
   - Connect the `pl_resetn0` from the Zynq MPSoC to the reset of the `led_blinker`
      - The reset coming from the PS system is an active low reset, you can add
         a `Vector Logic Utility` from the block design IP menu to flip it to be
         an active high reset by configuring it to be a `NOT`.
   - Connect the output of the `led_blinker: led_out` to the `led_out` port

4. **Validate the Design**
   - Select the `Validate Design` button or hit `F6` on your keyboard

5. **Regenerate the HDL Wrapper**
   - In the sources Window select the `kr260_starter_kit` and right click the `kr260_starter_kit_i`
   block design description and select `Create HDL Wrapper` and then allow vivado to manage the wrapper
   - The will create two wrappers, delete the old one and make sure the new one is selected as the top
   for the hierarchy in the design
   - Then make sure to run the `Generate Block Design` command under the `Ip Integrator` menu in the `Flow Navigator`

6. **Synthesize the Design**
   - In the `Flow Navigator` select `Run Synthesis` or press `F11`

7. **Run Implementation**
   - In the `Flow Navigator` select `Run Implementation`
   - Then `Open Implementation Design`

### **4. Add Constraints for the LED**

1. **Setup Pinning**
   - Open the I/O Ports tab through the top menu bar: `Windows -> I/O Ports`
   - Underneath `Scalar Ports` the `led_out` port will be available.
   - You will need to determine the output pin that you want to use for your design:
   KV260 Schematic:
   https://account.amd.com/en/forms/downloads/design-license.html?cid=1d3cd6fe-8f53-4acd-a319-bc7207d53357&filename=xtp683-kria-k26-carrier-card-schematic-orcad.zip

   KR260 Schematic:
   https://account.amd.com/en/forms/downloads/design-license.html?cid=bad0ada6-9a32-427e-a793-c68fed567427&filename=xtp743-kr260-schematic.zip

   Kria K26 SoM Constraints pinning:
   https://account.amd.com/en/forms/downloads/design-license.html?cid=29e0261a-9532-4a47-bb06-38c83bbbb8c0&filename=xtp685-kria-k26-som-xdc.zip

   If these links do not work they should be available:
   https://www.amd.com/en/products/system-on-modules/kria/k26/k26c-commercial.html#tabs-dc35e3aa31-item-0c7f19fef9-tab

   Navigate to the bottom of the page and look for the `Carrier Card Design Resources` section

   You will need to use the KV or KR schematic and the Kria K26 SOM Pinout to determine the
   correct mapping for your board.

   - Save with `ctrl+s` once you have determined the voltage and pin you will be using, save to the default xdc file.

   You will also need to setup your own `LED` circuit if your board does not come with a built in `LED`

   For reference on the KR-260 I will be using port `F8` and `LVCMOS18` for the voltage setting.
   Port `F8` corresponds to the built-in LED on the KR-260 board specifically LED: `UF 1`

### **5. Generate Bitstream and Export Hardware**

1. **Run Implementation Again**

2. **Run Generate Bitstream**

3. **Setup Drivers to run the Hardware Manager**
   ```
   cd /opt/Xilinx/Vivado/2024.1/data/xicom/cable_drivers/lin64/install_script/install_drivers/
   sudo ./install_drivers
   ```

   - Follow any instructions and unplug/replug in you serial cable (micro usb cable) on the board

4. **Open Hardware Manager**
   - Make sure your device is connected
   - Select `Open Target` under the `Open Hardware Manager` window in the `Flow Navigator`
   - Select `Auto Connect`, this will take a while... (5 - 10 mins)

5. **Program Device**
   - Select `Program Device` and then your device.
   - The bitstream file should be `/opt/Xilinx/Projects/KR260_HelloWorld/hardware/xilinx-kr260-starterkit-2024.1/kr260_starter_kit.runs/impl_1/kr260_starter_kit_wrapper.bit`
   - Select `Program`
   - confirm the design works

6. **Export Hardware**
   - `File -> Export -> Export Hardware`
   - `Next`
   - `Include bitstream`
   - XSA file name: `KR260_HelloWorld`
   - `Next`
   - `Finish`


---

## **Part III: Software Hello World - Creating a Custom Meta-Layer**

### **1. Creating a Custom Meta-Layer**

1. **Create a Shared Layer in a Common Directory**
   Instead of creating the layer within our project, we'll create it in a shared location:
   
   Create a directory for shared layers if it doesn't exist
   ```bash
   mkdir -p /opt/Xilinx/SharedLayers
   ```
   
   Create the custom layer directory structure manually
   ```bash
   mkdir -p /opt/Xilinx/SharedLayers/meta-kr260custom
   cd /opt/Xilinx/SharedLayers/meta-kr260custom
   mkdir -p conf recipes-apps classes
   ```

### **2. Creating the Layer Configuration File**

1. **Create the Layer Configuration File**
   ```bash
   code conf/layer.conf
   ```
   
   Add the following content:
   ```
   # We have a conf and classes directory, add to BBPATH
   BBPATH .= ":${LAYERDIR}"

   # We have recipes-* directories, add to BBFILES
   BBFILES += "${LAYERDIR}/recipes-*/*/*.bb \
               ${LAYERDIR}/recipes-*/*/*.bbappend"

   BBFILE_COLLECTIONS += "meta-kr260custom"
   BBFILE_PATTERN_meta-kr260custom = "^${LAYERDIR}/"
   BBFILE_PRIORITY_meta-kr260custom = "6"
   
   LAYERDEPENDS_meta-kr260custom = "core"
   LAYERSERIES_COMPAT_meta-kr260custom = "langdale"
   ```

2. **Understanding the Layer Configuration**

   The `layer.conf` file is critical for the Yocto build system to recognize and use our custom layer. Let's understand what each part does:

   - **BBPATH**: Adds the layer directory to BitBake's search path
     ```
     BBPATH .= ":${LAYERDIR}"
     ```
     This allows BitBake to find files in your layer.

   - **BBFILES**: Tells BitBake which recipe files (.bb) and append files (.bbappend) to look for
     ```
     BBFILES += "${LAYERDIR}/recipes-*/*/*.bb \
                 ${LAYERDIR}/recipes-*/*/*.bbappend"
     ```
     This pattern will include all .bb and .bbappend files in any recipes-* directory.

   - **BBFILE_COLLECTIONS**: Registers our layer with a unique name
     ```
     BBFILE_COLLECTIONS += "meta-kr260custom"
     ```
     Keeps track of all layers in the build system.

   - **BBFILE_PATTERN**: Defines which files belong to this layer
     ```
     BBFILE_PATTERN_meta-kr260custom = "^${LAYERDIR}/"
     ```
     This pattern says "all files under this layer's directory belong to this layer."

   - **BBFILE_PRIORITY**: Sets the layer's priority (higher numbers have more priority)
     ```
     BBFILE_PRIORITY_meta-kr260custom = "6"
     ```
     If two layers provide the same recipe, the one with higher priority wins.

   - **LAYERDEPENDS**: Defines dependencies on other layers
     ```
     LAYERDEPENDS_meta-kr260custom = "core"
     ```
     Our layer requires the "core" layer to function.

   - **LAYERSERIES_COMPAT**: Specifies which Yocto releases are compatible
     ```
     LAYERSERIES_COMPAT_meta-kr260custom = "langdale"
     ```
     Ensures compatibility with specific Yocto Project releases (Langdale, which corresponds to PetaLinux 2024.1).

### **3. Creating a Simple Hello World C Application in the Custom Layer**

1. **Create Recipe Directories**
   ```bash
   mkdir -p /opt/Xilinx/SharedLayers/meta-kr260custom/recipes-apps/hello-kr260/files
   ```

2. **Create the C Source File**
   ```bash
   code /opt/Xilinx/SharedLayers/meta-kr260custom/recipes-apps/hello-kr260/files/hello-kr260.c
   ```
   
   Add the following C code:
   ```c
   #include <stdio.h>
   
   int main() {
       printf("Hello World from shared meta-layer on KR260!\n");
       return 0;
   }
   ```

3. **Create Makefile**
   ```bash
   code /opt/Xilinx/SharedLayers/meta-kr260custom/recipes-apps/hello-kr260/files/Makefile
   ```
   
   Add the following content:
   ```makefile
   APP = hello-kr260

   # Add any other source files the application needs
   APP_OBJS = hello-kr260.o

   all: $(APP)

   $(APP): $(APP_OBJS)
      $(CC) $(LDFLAGS) -o $@ $(APP_OBJS) $(LDLIBS)

   clean:
      -rm -f $(APP) *.elf *.gdb *.o

   .PHONY: all clean
   ```

4. **Create Recipe File**
   ```bash
   code /opt/Xilinx/SharedLayers/meta-kr260custom/recipes-apps/hello-kr260/hello-kr260.bb
   ```
   
   Add the following content:
   ```
   SUMMARY = "Simple hello world application"
   SECTION = "examples"
   LICENSE = "MIT"
   LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"

   SRC_URI = "file://hello-kr260.c \
            file://Makefile \
            "

   S = "${WORKDIR}"

   do_compile() {
      oe_runmake
   }

   do_install() {
      install -d ${D}${bindir}
      install -m 0755 hello-kr260 ${D}${bindir}
   }
   ```

5. **Understanding the BitBake Recipe File**

   The `.bb` recipe file tells the build system how to build and install our application:

   - **SUMMARY/SECTION**: Metadata for categorizing and describing the recipe
     ```
     SUMMARY = "Simple hello world application"
     SECTION = "examples"
     ```

   - **LICENSE/LIC_FILES_CHKSUM**: Required license information
     ```
     LICENSE = "MIT"
     LIC_FILES_CHKSUM = "file://${COMMON_LICENSE_DIR}/MIT;md5=0835ade698e0bcf8506ecda2f7b4f302"
     ```
     The checksum ensures the license text hasn't changed.

   - **SRC_URI**: Lists the source files needed to build the package
     ```
     SRC_URI = "file://hello-kr260.c \
                file://Makefile \
               "
     ```
     These files will be copied from the `files/` directory to the build workspace.

   - **S**: Sets the source directory where the build commands run
     ```
     S = "${WORKDIR}"
     ```
     ${WORKDIR} is where the build system places files from SRC_URI.

   - **do_compile()**: Defines how to compile the application
     ```
     do_compile() {
     	oe_runmake
     }
     ```
     Calls the Makefile we created earlier.

   - **do_install()**: Defines how to install the application into the target filesystem
     ```
     do_install() {
     	install -d ${D}${bindir}
     	install -m 0755 hello-kr260 ${D}${bindir}
     }
     ```
     - Creates the destination directory in the target filesystem
     - Installs the executable to the standard binary directory (/usr/bin)
     - Sets executable permissions (0755)

### **4. Adding the Shared Layer to PetaLinux Configuration**

Now that we've created the shared layer with its application, we need to add it to our PetaLinux project:

1. **Edit the bblayers.conf File**
   ```bash
   cd /opt/Xilinx/Projects/KR260_HelloWorld
   code project-spec/meta-user/conf/petalinuxbsp.conf
   ```
   
   Add the following line at the end:
   ```
   IMAGE_INSTALL:append = " hello-kr260"
   ```

2. **Understanding IMAGE_INSTALL:append**
   
   The `IMAGE_INSTALL:append` directive tells the build system to add packages to the root filesystem:
   
   - It adds our `hello-kr260` application to the list of packages installed in the final image
   - The space before "hello-kr260" is important - without it, the value would be incorrectly appended
   - Using `:append` ensures we're adding to the existing list rather than replacing it
   - This is how we ensure our application from the custom layer is included in the built image

3. **Configure PetaLinux to Use the Shared Layer**
   ```bash
   cd /opt/Xilinx/Projects/KR260_HelloWorld
   petalinux-config
   ```
   
   Navigate to: `Yocto Settings → User Layers`

   - Update `user layer 0` path to
   ```
   /opt/Xilinx/SharedLayers/meta-kr260custom
   ```

   save then exit

4. **Benefits of Using a Shared Layer**
   - The layer can be reused across multiple projects
   - Updates to the layer automatically apply to all projects using it
   - Provides a central location for custom applications and modifications
   - Simplifies maintenance when working with multiple PetaLinux projects

### **5. Updating Uboot Env Variables**

The goal of this is to update the uboot build so that when we flash the uboot we don't have to continually add/set
the boot command like so:

```
setenv bootcmd "tftpboot ${loadaddr} image.ub; tftpboot ${fdt_addr_r} system.dtb; bootm ${loadaddr} - ${fdt_addr_r}"
saveenv
run bootcmd
```


1. Make sure you are in the 
   ```
   cd /opt/Xilinx/Projects/KR260_HelloWorld
   ```

2. Create/Add to the `bbappend` for the u-boot-xlnx recipe
   ```
   code project-spec/meta-user/recipes-bsp/u-boot/u-boot-xlnx_%.bbappend
   ```

   Add this line to the bottom of the file if it does not exist already:

   ```
   FILESEXTRAPATHS:prepend := "${THISDIR}/files:"
   ```

3. Then add a `vars` file to `project-spec/meta-user/recipes-bsp/u-boot/files/`

   ```
   code project-spec/meta-user/recipes-bsp/u-boot/files/vars
   ```

   Then add this inside the file:
   ```
   # Essential addresses used by the boot command
   loadaddr=0x10000000
   fdt_addr_r=0x40000000

   # The actual boot command
   bootcmd=tftpboot ${loadaddr} image.ub; tftpboot ${fdt_addr_r} system.dtb; bootm ${loadaddr} - ${fdt_addr_r}
   ```



### **6. Building the PetaLinux Project with the Shared Layer**

1. **Update Hardware for petalinux project and turn on FPGA Manager**
   ```bash
   cd /opt/Xilinx/Projects/KR260_HelloWorld
   petalinux-config --get-hw-description=./hardware/xilinx-kr260-starterkit-2024.1/KR260_HelloWorld.xsa
   ```   
   then turn on the FPGA Manager in petalinux-config
   ```
   FPGA Manager → [*] Fpga Manager
   ```
   
   save and exit

   Then package the bitstream to be available in petalinux
   ```
   petalinux-create apps --template dfx_dtg_zynqmp_full -n blinky-led --srcuri ./hardware/xilinx-kr260-starterkit-2024.1/KR260_HelloWorld.xsa --enable
   ```

2. **Build the Complete Project**
   ```bash
   cd /opt/Xilinx/Projects/KR260_HelloWorld
   petalinux-build
   ```

3. **Package the Boot Files**
   ```bash
   petalinux-package boot --fsbl images/linux/zynqmp_fsbl.elf \
      --u-boot images/linux/u-boot.elf --pmufw images/linux/pmufw.elf \
      --fpga project-spec/hw-description/KR260_HelloWorld.bit --force
   ```

4. **Update NFS**
   ```bash
   sudo tar --same-owner -xzf /srv/tftp/rootfs.tar.gz -C /srv/nfs/shared/petalinux-nfs/
   ```
5. **Copy Boot File to NFS Server** 
   ```
   cp images/linux/BOOT.BIN /srv/nfs/shared/petalinux-nfs/home/petalinux/
   ```

6. **Start Kria Board and Login/Update BOOT.BIN**
   ```
   sudo xmutil bootfw_update -i /home/petalinux/BOOT.BIN
   ```
   
   reboot and spam enter while connect via a serial terminal to check that the boot env variables updated   
   ```
   print env
   ```

   You should see `bootcmd` is:
   ```
   bootcmd=tftpboot 0x8000000 image.ub; tftpboot 0x40000000 system.dtb; bootm 0x8000000 - 0x40000000
   ```

   this means you should just be able to use the command and boot into linux
   ```
   run bootcmd
   ```

   Remember to apply the needed uboot firmware with this always needs to be done if you want to update the uboot:
   ```
   sudo xmutil bootfw_update -v
   ```



---

## **Part IV: Testing the Hardware and Software Hello World**

1. **Login via serial or SSH to the Kria Board**

2. **Test Software Hello World**
   
   Simply run this command inside the `Kria`:
   ```
   hello-kr260
   ```

   and this should print out:
   ```
   Hello World from shared meta-layer on KR260!
   ```

3. **Test the Hardware Hello World**

   Right now to run the hardware design while logged into the kria use the 
   following command:

   ```
   sudo fpgautil -b /lib/firmware/xilinx/blinky-led/blinky-led.bin
   ```

   You should see your LED Blinking now!

---

## **5. Conclusion**

In this lab, you have successfully:
1. **Created a copy of the base PetaLinux project**
2. **Modified a hardware design to create an LED blinker in VHDL**
3. **Integrated the blinker with the Zynq UltraScale+ MPSoC**
4. **Created a shared custom meta-layer with a "Hello World" application**
5. **Built and tested a complete hardware and software hello world**


---
