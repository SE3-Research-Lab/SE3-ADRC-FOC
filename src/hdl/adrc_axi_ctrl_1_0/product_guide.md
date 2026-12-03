# ADRCStepperMotor_ip v1.0 — Product Guide

**Field-Oriented ADRC Stepper Motor Controller, AXI4-Lite Slave**

HDL Coder IP core generated from the Simulink model
`FPGA_Compatible_FirstOrderADRC` (subsystem *Stepper Motor FOC Controller*,
model version 7.125). It is a complete closed-loop controller for a two-phase
hybrid stepper motor. It contains a quadrature-encoder decoder, ADC current
scaling, a position P-loop, a first-order ADRC velocity loop, first-order ADRC
d/q current loops with Park / inverse-Park transforms, and per-phase PWM
generation. Configuration and setpoints are written over AXI4-Lite. Sensor
inputs and PWM outputs are external fabric ports.

This core is a **complete rewrite of the Simulink model**, not an increment
on the previous design. It supersedes `adrc_axi_ctrl v1.0`, which was a
hand-written AXI wrapper around `Subsystem.vhd` with synthetic feedback. The
register map, the clocking model, the I/O and the block structure are all
different, and **no software written for `adrc_axi_ctrl` is compatible with
this core.**

---

## Project

Graduate research project, **SE3 Research Lab, Montana State University**.

| Role | Name |
|---|---|
| Principal Investigator | Dr. David Miller |
| Project Advisor | Dr. Michael Edens |
| Primary Contributors | Caleb Binfet, Timothy Currie |

### Goal

The goal is to drive a two-phase stepper motor continuously under **Field
Oriented Control**, instead of conventional open-loop step mode. The motor's
own current control loop can then act as a sensing element during machining
(mill and lathe work). The primary target is **linear force sensing through
current control**: cutting load is inferred from the current needed to hold
the commanded position. More sensing modalities are expected as the platform
matures.

Under FOC the motor runs as a synchronous AC machine. Torque production is
smooth and continuous, and the q-axis current becomes a usable proxy for
applied load. The ADRC loops provide disturbance rejection, so cutting forces
appear as an estimable disturbance term instead of as uncorrected position
error.

---

## Target Hardware and Tools

| Item | Value |
|---|---|
| Board | AMD/Xilinx Kria KR260 Robotics Starter Kit |
| Device | `xck26-sfvc784-2LV-c` (K26 SOM) |
| Generator | MATLAB / Simulink / HDL Coder 26.1, target platform *Generic Xilinx Platform* |
| Integration | Vivado 2025.2, PetaLinux |
| IP identifier (VLNV) | `SE3ResearchLab:ip:ADRCStepperMotor_ip:1.0` |
| IP repository | `src/hdl/adrc_hdl_prj/ipcore/ADRCStepperMotor_ip_v1_0` |
| Generated HDL (reference) | `src/hdl/adrc_hdl_prj/hdlsrc/FPGA_Compatible_FirstOrderADRC` |
| C register header | `ipcore/ADRCStepperMotor_ip_v1_0/include/ADRCStepperMotor_ip_addr.h` |
| HDL Coder report | `ipcore/ADRCStepperMotor_ip_v1_0/doc/FPGA_Compatible_FirstOrderADRC_ip_core_report.html` |
| Build timestamp | `0x9BB04834` = 2612021300 (2026-12-02 13:00) |

---

## Clocking

| Item | Value |
|---|---|
| Model base rate | 5 ns, so **`IPCORE_CLK` must be 200 MHz** |
| PWM carrier | 4000 clocks = 20 µs, **50 kHz** |
| Current loop (ADC sample, Park, d/q ADRC) | 1/4000 of base = 20 µs, **50 kHz** |
| Velocity ADRC loop | 1/80000 of base = 400 µs, **2.5 kHz** |
| Position P-loop | Combinational, evaluated at the current-loop rate |
| Encoder decoder | Every clock (200 MHz) |

> [!IMPORTANT]
> **Hard requirement: `IPCORE_CLK` must be exactly 200 MHz.** The core will
> synthesise and run at any frequency, but only 200 MHz gives correct
> behaviour.

The design has a **single clock domain**. The slower parts of the controller
do not run on separate slower clocks. They run on the 200 MHz clock and are
gated by single-cycle clock-enable pulses from the HDL Coder timing
controller (`..._Stepper_Motor_FOC_Controller_tc.vhd`), at 1-in-4000 and
1-in-80000. Data moving between rates goes through the Simulink Rate
Transition blocks, which are generated as enable-qualified registers. No
clock-domain-crossing logic is needed or present between the loop rates.

The rates are therefore defined as clock-cycle counts. The loop rates, the
PWM carrier, the encoder velocity estimator (a 200 MHz period counter) and
the discretised ADRC gains are all derived from the 200 MHz clock. At any
other clock frequency the loop rates, the PWM frequency and the velocity
scaling all change in proportion, and the gains no longer match the
simulation.

The constraint file
`constraint/ADRCStepperMotor_ip_src_Stepper_Motor_FOC_Controller_constraints.xdc`
declares multicycle paths (4000 and 80000) for the slow-rate logic. It must
stay in the IP's file group. Without it the 200 MHz design is unlikely to
close timing.

> [!IMPORTANT]
> **Use the same 200 MHz clock for `AXI4_Lite_ACLK` and `IPCORE_CLK`.**
> The AXI register file is clocked by `AXI4_Lite_ACLK`, and its outputs feed
> the controller (`IPCORE_CLK` domain) with no synchroniser. The register
> file's reset also comes from the `IPCORE_CLK` reset synchroniser. The core
> has no clock-domain crossing, so separate clocks will cause metastability
> and torn multi-bit values.

The deployed overlay in `ubuntuArm-Docker/modules/adrc_module` was built for
the earlier IP. It provides `pl_clk0` = 20 MHz and `pl_clk1` = 100 MHz. The
block design needs a 200 MHz PL clock (either `pl_clk` set to 200 MHz or a
Clocking Wizard output), and the overlay must be regenerated.

---

## Interfaces

### Bus and system

| Port | Dir | Width | Notes |
|---|---|---|---|
| `IPCORE_CLK` | in | 1 | Controller clock, 200 MHz. |
| `IPCORE_RESETN` | in | 1 | Active-low. Combined with the soft reset, then synchronised to `IPCORE_CLK` (2 FF). |
| `AXI4_Lite_*` | — | — | AXI4-Lite slave. 32-bit data, **16-bit address (64 KB aperture)**. |
| `AXI4_Lite_ACLK` | in | 1 | Must be the same clock as `IPCORE_CLK` (see *Clocking*). |
| `AXI4_Lite_ARESETN` | in | 1 | Active-low. Resets the AXI handshake state machine only. |

### External (fabric) ports

| Port | Dir | Type | Function |
|---|---|---|---|
| `adc_phase_a_input` | in | uint16 | Phase-A current ADC code, sampled at 50 kHz. |
| `adc_phase_b_input` | in | uint16 | Phase-B current ADC code, sampled at 50 kHz. |
| `enc_a_feedback` | in | 1 | Quadrature encoder channel A. |
| `enc_b_feedback` | in | 1 | Quadrature encoder channel B. |
| `measured_load` | in | uint16 | **Reserved for V2.** Not yet connected inside the controller. Tie to 0. |
| `va_out` | out | 1 | Phase-A PWM (50 kHz). |
| `vb_out` | out | 1 | Phase-B PWM (50 kHz). |
| `va_direction` | out | 1 | Phase-A polarity. `1` when the commanded voltage is ≤ 0. |
| `vb_direction` | out | 1 | Phase-B polarity. `1` when the commanded voltage is ≤ 0. |

The design expects an H-bridge per phase, driven as PWM magnitude plus
direction (sign-magnitude). It does not use complementary or centre-aligned
SVPWM.

---

## Register Map

Byte offsets from the base address assigned in the Vivado Address Editor. The
names match `ADRCStepperMotor_ip_addr.h` (suffix `_ADRCStepperMotor_ip`
omitted).

| Offset | Name | Access | Type | Reset | Function |
|---|---|---|---|---|---|
| `0x000` | `IPCore_Reset` | W | bit 0 | 0 | Write 1 to soft-reset the whole core. Self-clearing. |
| `0x004` | `IPCore_Enable` | W | bit 0 | **1** | Controller clock-enable. 0 freezes every register in the controller. |
| `0x008` | `IPCore_Timestamp` | **R** | uint32 | — | Build ID `0x9BB04834`. |
| `0x100` | `Position_Target` | W | sfix32_En16 | 0 | Mechanical position setpoint, radians. |
| `0x104` | `id_ref` | W | sfix32_En20 | 0 | d-axis current reference, amps. Clamped to ±2.4 A. |
| `0x108` | `adc_phase_a_offset` | W | uint16 [15:0] | 0 | ADC code at zero current, phase A. |
| `0x10C` | `adc_phase_b_offset` | W | uint16 [15:0] | 0 | ADC code at zero current, phase B. |
| `0x110` | `preset_val` | W | int32 | 0 | Encoder position preset, counts. |
| `0x114` | `preset_en` | W | bit 0 | 0 | While 1, the position counter is forced to `preset_val`. |
| `0x118` | `elec_zero` | W | bit 0 | 0 | While 1, the electrical-angle counter is forced to 0. |
| `0x11C` | `angle_override` | W | uint16 [15:0] | 0 | **Reserved for V2.** No effect in this build. |
| `0x120` | `override_en` | W | bit 0 | 0 | **Reserved for V2.** No effect in this build. |
| `0x124` | `pos_freeze` | W | bit 0 | 0 | **Reserved for V2.** No effect in this build. |
| `0x200`–`0x238` | `adrc_gains[0..14]` | W | sfix32_En20 ×15 | 0 | Gain vector, one word per element (see below). |
| `0x240` | `adrc_gains_Strobe` | W | bit 0 | — | Write 1 to apply all 15 gain words together. |

### Gain vector layout

| Index | Offset | Name | Loop | Rate |
|---|---|---|---|---|
| 0 | `0x200` | `KPth` | Position P-gain, rad error → rad/s command | 50 kHz |
| 1 | `0x204` | `K1_s_bs` | Velocity ADRC | 2.5 kHz |
| 2 | `0x208` | `beta_s_1` | Velocity ADRC | 2.5 kHz |
| 3 | `0x20C` | `beta_s_2` | Velocity ADRC | 2.5 kHz |
| 4 | `0x210` | `gam_s_1` | Velocity ADRC | 2.5 kHz |
| 5 | `0x214` | `gam_s_2` | Velocity ADRC | 2.5 kHz |
| 6 | `0x218` | `alpha_s_1` | Velocity ADRC | 2.5 kHz |
| 7 | `0x21C` | `alpha_s_2` | Velocity ADRC | 2.5 kHz |
| 8 | `0x220` | `k1_iqd_biq` | Current ADRC (shared by d and q) | 50 kHz |
| 9 | `0x224` | `beta_iqd_1` | Current ADRC | 50 kHz |
| 10 | `0x228` | `beta_iqd_2` | Current ADRC | 50 kHz |
| 11 | `0x22C` | `gam_iqd_1` | Current ADRC | 50 kHz |
| 12 | `0x230` | `gam_iqd_2` | Current ADRC | 50 kHz |
| 13 | `0x234` | `alpha_iqd_1` | Current ADRC | 50 kHz |
| 14 | `0x238` | `alpha_iqd_2` | Current ADRC | 50 kHz |

The d-axis and q-axis current controllers use the **same** seven gains. There
is no way to tune the two axes independently.

### Register behaviour

These rules are generated by HDL Coder and must be followed by any driver:

- **Registers are write-only.** Only `IPCore_Timestamp` (`0x008`) can be read
  back. Every other address, including unmapped ones, reads `0x00000000` with
  an `OKAY` response, so software must keep its own shadow copy of the
  configuration.
- **Writes must be full 32-bit words.** A write is accepted only when
  `WSTRB = 0xF`. Byte or half-word writes are silently discarded, and the
  response is still `OKAY`. This is intentional. The driver enforces it by
  doing every access through a single 32-bit write helper (`writel` /
  `iowrite32`), and never with `writeb`/`writew`, `memcpy_toio` or packed
  structs.
- **`BRESP` / `RRESP` are always `OKAY`.** Bus errors are never signalled.
- **Gain writes are double-buffered (intentional).** Writes to
  `0x200`–`0x238` go to staging registers and do **not** affect the
  controller. The controller sees the new values only after a write of 1 to
  `0x240`, which copies all 15 at once in a single clock. This guarantees the
  loops never run with a half-updated gain set. Staging registers keep their
  values after the strobe, so a single gain can be changed by rewriting one
  word and strobing again. A gain write with no strobe after it has no
  effect.
- **Scalar registers take effect immediately (intentional).** Every register
  outside the gain vector is applied on the next clock, with no strobe. Each
  loop then picks the new value up at its next sample (the Rate Transition
  inputs). Within one loop period a sequence of writes to different scalar
  registers can be seen partly applied. Where several scalars must change
  together, freeze the controller while writing them.
- **Soft reset (`0x000`) resets everything**: the controller state, every
  configuration register (gains, setpoints, offsets) and `IPCore_Enable`,
  which returns to **1**. The configuration must be rewritten afterwards.
- **`IPCore_Enable` resets to 1**, so the controller starts running as soon as
  reset is released, using all-zero gains and setpoints.

---

## Signal Chain and Units

```
enc A/B ─► Encoder_Decoder ─┬─ position_counts ─► ×2π/20000 ─► θ_mech (rad) ─┐
                            ├─ elec_count (0..399) ─► ×2π/400 ─► θ_elec ───┐  │
                            └─ ω (rad/s, period-based) ─► 19-clk delay ─┐  │  │
                                                                        │  │  │
Position_Target ─► [ KPth·(θ_ref − θ_mech) ] ─► sat ±35.5 rad/s ─► ω_ref │  │  │
                                                                        ▼  │  │
                              Velocity ADRC (2.5 kHz) ─► sat ±4.243 A ─► iq_ref
ADC A/B − offset ─► ×1.25/16384 A ─► Park(θ_elec) ─► id, iq             │  │
id_ref ─► sat ±2.4 A ───────────────────────────────────────────────────┤  │
                              Current ADRC d/q (50 kHz) ─► sat ±48 V ─► vd, vq
                              1-period delay ─► Inverse Park(θ_elec) ─► va, vb
                              PWM gen: duty = |v| / 48 V, dir = (v ≤ 0) ─► va_out/vb_out
```

| Quantity | Scaling |
|---|---|
| Mechanical position | 20000 counts/rev (5000-line encoder, ×4 decoding). `θ = counts · 2π / 20000`. |
| Electrical angle | 400 counts per electrical cycle, so **50 pole pairs** (1.8° motor). |
| Phase current | `I = (code − offset) · 1.25 / 16384` A ≈ 76.3 µA/LSB. The span is about ±2.5 A around the offset. |
| Bus voltage (implied) | 48 V. PWM compare counts = `|v| · 4000 / 48`. |
| Velocity command limit | ±35.5 rad/s (≈ 339 rpm). |
| q-current limit | ±4.243 A (3·√2). |
| d-current limit | ±2.4 A. |

### Fixed-point conversion

| Type | Encode | Decode | Range / resolution |
|---|---|---|---|
| sfix32_En16 | `raw = round(x · 65536)` | `x = raw / 65536.0` | ±32768, 15.3 µ |
| sfix32_En20 | `raw = round(x · 1048576)` | `x = raw / 1048576.0` | ±2048, 0.95 µ |
| int32 / uint16 | as-is | as-is | — |

Store values as signed 32-bit two's complement in the full register. Software
must saturate before encoding, because an out-of-range value wraps.

### Encoder control bits

`preset_en` and `elec_zero` act as **levels**, not edges. While either bit is
1, its counter is held (position at `preset_val`, electrical angle at 0) and
encoder edges are ignored. To preset or zero a counter, write 1 and then
write 0. Electrical-angle alignment is not automatic. Software must align the
rotor (for example, inject `id_ref` with gains that hold `iq = 0`) and then
pulse `elec_zero`.

---

## Programming Sequence

1. Load the PL image (`xmutil loadapp <app-name>`).
2. Read `0x008`, and check that it reads `0x9BB04834`. This confirms the
   bitstream and the address mapping.
3. Write `IPCore_Enable = 0`, because it comes out of reset enabled.
4. Write `adc_phase_a_offset` and `adc_phase_b_offset`. Measure these with the
   bridge disabled.
5. Write the 15 gain words to `0x200`–`0x238`, then write `1` to `0x240`.
6. Write `id_ref` and `Position_Target`. Preset the position if required
   (`preset_val`, then `preset_en` 1 → 0).
7. Align the rotor, then pulse `elec_zero` (1 → 0).
8. Write `IPCore_Enable = 1`.

Quick check with `devmem` (substitute the real base address):

```sh
BASE=0xA0010000
devmem $((BASE+0x008)) 32                 # expect 0x9BB04834
devmem $((BASE+0x004)) 32 0               # freeze
devmem $((BASE+0x200)) 32 0x00100000      # KPth = 1.0 (En20)
devmem $((BASE+0x240)) 32 1               # apply gains
devmem $((BASE+0x100)) 32 0x00020000      # Position_Target = 2.0 rad (En16)
devmem $((BASE+0x004)) 32 1               # run
```

Readback is limited to the timestamp, so the PS↔PL path is verified by
reading `0x008` and by observing the PWM / direction pins (ILA or scope).

---

## Known Limitations

### No status or telemetry readback — *fix required (Simulink)*

The core has no AXI output registers. Software cannot read position,
velocity, currents, `vd`/`vq`, PWM duty or a fault flag. The research goal of
**estimating force from q-axis current therefore has no data path to the PS
in this build**.

*Cause:* HDL Coder generates readable registers only for DUT **outports**
mapped to AXI4-Lite. The only outports in this model (`va_out`, `vb_out`,
`va_direction`, `vb_direction`) are mapped to *External Port*. The *Enable
readback on AXI4 slave write registers* option was also off, so the write
registers cannot be read back either.

*Planned fix (next regeneration):* turn on write-register readback, and add
telemetry outports mapped to AXI4-Lite. The telemetry is grouped into a
vector so that HDL Coder adds a read strobe and a snapshot is coherent.

### Unused inputs — reserved for V2

`angle_override`, `override_en`, `pos_freeze` and the external
`measured_load` port are placeholders for features planned in **V2**: open-loop
angle override for commissioning, position-loop freeze, and an external load
measurement for force-sensing calibration. In this build they are not wired
to anything. Synthesis removes their logic. Writes to them are accepted and
have no effect. Drivers should not expose them as working controls until V2.

### `IPCore_Enable` is not a safe stop — *fix required (Simulink)*

`IPCore_Enable` is generated by HDL Coder. It resets to 1, and its reset
value cannot be configured. It drives the controller's clock-enable, so
clearing it **freezes** every register, including the PWM counter, instead
of stopping the motor. The controller therefore runs, with zero gains, as
soon as reset is released.

*Planned fix (next regeneration):* add a model-level `ctrl_halt` AXI4-Lite
register with **reset value 1**. While it is 1, the controller is held
stopped: the ADRC states are cleared, `vd`/`vq` are forced to 0 and the PWM
pins are driven low, while the encoder keeps counting. Writing 0 releases the
controller. `IPCore_Enable` is then left at 1 and is used for debug freeze
only.

### PWM pin states during reset and freeze — *fix required (Simulink)*

- While reset is asserted, the PWM counter and the commanded voltage are both
  0. The comparator `counter > compare` is false, so **`va_out`/`vb_out` are
  held at 1 and `*_direction` at 1 for the whole duration of reset.**
- At zero commanded voltage, each phase still emits a one-clock (5 ns) high
  pulse per PWM period.
- `IPCore_Enable = 0` stops the PWM counter, so the PWM pins **hold whatever
  level they had**, which may be 1.

None of these give a safe "bridge off" state.

*Planned fix (next regeneration):*
- Change the PWM comparator to `PWM = counter < compare`, so a duty of 0 is
  continuously low and a duty of 4000 is continuously high.
- Gate the PWM with `NOT ctrl_halt`.
- Register the PWM and direction outputs with an initial value of 0, so the
  pins come from flip-flops and are low during reset.

Until that build exists, the power stage needs a separate hardware enable
that software controls (for example a GPIO driving the gate-driver enable).
That enable must be deasserted before reset, before freeze and before the
overlay is unloaded. Keep the hardware enable even after the fix, as an
independent interlock.

### Encoder inputs are not synchronised — handled in Vivado

`enc_a_feedback`/`enc_b_feedback` pass through a single register before
edge detection, and this is by design. The core expects its inputs to be
already synchronous to `IPCORE_CLK`. Synchronisation is done in the Vivado
block design: insert a 2-FF synchroniser (and preferably a few-clock glitch
filter) between each encoder pin and the IP, for example with
`xpm_cdc_single` or a small RTL module. Connecting raw encoder pins directly
to the IP is not supported.

### Clock requirement

See *Clocking*. The design is valid only at 200 MHz. The AXI clock and the
core clock must be the same 200 MHz clock, because the generated AXI
register file has no clock-domain crossing to the controller.

### Shared d/q gains

One set of current-loop gains serves both axes. This is adequate for a
non-salient hybrid stepper (Ld ≈ Lq) but cannot be tuned per axis.

### Constants unvalidated against hardware

The encoder resolution (20000), pole pairs (50), ADC scale (1.25/16384 A/LSB),
bus voltage (48 V) and saturation limits are fixed in the HDL. Each needs to
be confirmed against the physical motor, encoder, current-sense front end and
supply. A change to any of them requires regeneration from Simulink.

### Resolved since `adrc_axi_ctrl` v1.0

| Previous limitation | Status |
|---|---|
| `clk_enable` static level, model ran on every AXI clock | Resolved. HDL Coder timing controller generates the 50 kHz and 2.5 kHz enables. |
| Single encoder port serving position and commutation | Resolved. The encoder decoder produces separate `position_counts` and modulo-400 `elec_count`. |
| Synthetic feedback over AXI | Resolved. ADC and encoder are now external ports. |
| ADC MSB unloaded | Resolved. The ADC path is 32-bit after offset subtraction. |
| sfix16_En8 parameters | Replaced by 32-bit En16/En20 registers. |

---

## Integration Notes

### Block design

1. Add the IP repository `src/hdl/adrc_hdl_prj/ipcore` and instantiate
   `ADRCStepperMotor_ip`.
2. Provide a 200 MHz clock to both `IPCORE_CLK` and `AXI4_Lite_ACLK`. Drive
   both resets from a Processor System Reset on that clock.
3. Connect `AXI4_Lite` to `M_AXI_HPM0_LPD` (or FPD) via SmartConnect. The
   interconnect handles any width or clock conversion upstream of the IP.
4. Assign a 64 KB segment in the Address Editor, and record the base address
   for the overlay and driver.
5. Add 2-FF synchronisers on the encoder inputs. Add an ADC interface block
   that delivers `adc_phase_*_input`, sampled in step with the 50 kHz current
   loop. Add a gate-driver enable (AXI GPIO).
6. Add pin constraints for the encoder, ADC, PWM, direction and enable pins
   (PMOD or RPi header on the KR260).

### Regenerating the IP

Regenerate from Simulink with HDL Workflow Advisor (IP Core Generation,
Generic Xilinx Platform). The packager script is
`prj_ip/vivado_ip_package.tcl`. In the consuming project, run Report IP Status
→ Upgrade, clear the IP cache, re-validate and regenerate output products. The
timestamp register changes on each regeneration and is a convenient check
that the deployed bitstream is current.

### Deployment

The KR260 uses the Kria accelerated-application model. Export the XSA with
bitstream, then generate the device-tree fragment. Its node will carry a
`compatible` string derived from the VLNV (expected
`xlnx,ADRCStepperMotor-ip-1.0` or similar; verify against the generated DTS).
Build the `.dtbo` with `dtc -@`, convert the bitstream with bootgen, and place
`.bit.bin`, `.dtbo` and `shell.json` in `/lib/firmware/xilinx/<app-name>/`.
Load with `xmutil loadapp <app-name>`.

The files currently in `ubuntuArm-Docker/modules/adrc_module`
(`adrc.bit*`, `adrc.dtbo`, `adrc-overlay.dts`) belong to the **previous**
`adrc_axi_ctrl` IP (`compatible = "xlnx,adrc-axi-ctrl-1.0"`, 20 MHz clock,
7-bit address) and must be rebuilt for this core.

---

## Roadmap

| Item | Status |
|---|---|
| Full FOC + ADRC chain in fabric | Complete |
| Multi-rate timing (50 kHz current / 2.5 kHz velocity) | Complete |
| Quadrature encoder decoder (position + electrical angle + velocity) | Complete |
| ADC offset / scaling | Complete |
| PWM + direction outputs | Complete |
| AXI readback of write registers | Next regeneration (Simulink) |
| Telemetry outputs (id, iq, position, velocity, disturbance estimate) | Next regeneration (Simulink) |
| `ctrl_halt` register, reset value 1 (halted) | Next regeneration (Simulink) |
| PWM outputs low in reset / halt, zero-duty glitch removed | Next regeneration (Simulink) |
| Block design at 200 MHz, encoder synchronisers, pin constraints, new overlay | Planned (Vivado) |
| Linux driver for new register map | Planned |
| ADC interface block | Planned |
| Gate-driver enable / fault handling | Planned |
| `angle_override` / `override_en` / `pos_freeze` / `measured_load` | V2 |
| Fixed-point and gain validation against hardware | Planned |
| Force estimation from q-axis current | Research objective |

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-07 | `adrc_axi_ctrl` initial packaging. 23-register map, synthetic feedback only. |
| 2.0 | 2026-12 | Replaced by HDL Coder IP `ADRCStepperMotor_ip` v1.0 (build 2612021300). New register map, 200 MHz multi-rate design, external encoder/ADC inputs and PWM outputs, strobed 15-element gain vector, write-only registers. |

---

*SE3 Research Lab, Montana State University.*
