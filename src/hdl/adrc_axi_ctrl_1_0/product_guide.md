# ADRCStepperMotor_ip v1.1 — Product Guide

**Field-Oriented ADRC Stepper Motor Controller, AXI4-Lite Slave**

HDL Coder IP core generated from the Simulink model
`FPGA_Compatible_FirstOrderADRC` (subsystem *Stepper Motor FOC Controller*).
It is a complete closed-loop controller for a two-phase hybrid stepper motor.
It contains a quadrature-encoder decoder, ADC current scaling, a position
P-loop, a first-order ADRC velocity loop, first-order ADRC d/q current loops
with Park / inverse-Park transforms, per-phase PWM generation, a PWM output
safety gate and a telemetry snapshot. Configuration and setpoints are written
over AXI4-Lite. Telemetry is read over AXI4-Lite. Sensor inputs and PWM
outputs are external fabric ports.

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
| Primary Contributors | Timothy Ellis |
| Past Contributors | Caleb Binfet, Timothy (Drew) Currie |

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
error. In v1.1 the measured `iq`, the clamped `iq_ref` and the internal ADRC
controller states are readable over AXI. The ADRC blocks are realised in
transfer-function (controller) form, so none of their states is an
explicit disturbance estimate (see *Telemetry*).

---

## Target Hardware and Tools

| Item | Value |
|---|---|
| Board | AMD/Xilinx Kria KR260 Robotics Starter Kit |
| Device | `xck26-sfvc784-2LV-c` (K26 SOM) |
| Generator | MATLAB / Simulink / HDL Coder 26.1, target platform *Generic Xilinx Platform* |
| Integration | Vivado 2025.2, PetaLinux |
| IP identifier (VLNV) | `SE3ResearchLab:ip:ADRCStepperMotor_ip:1.1` |
| IP repository | `src/hdl/adrc_hdl_prj/ipcore/ADRCStepperMotor_ip_v1_1` |
| Generated HDL (reference) | `src/hdl/adrc_hdl_prj/hdlsrc/FPGA_Compatible_FirstOrderADRC` |
| C register header | `ipcore/ADRCStepperMotor_ip_v1_1/include/ADRCStepperMotor_ip_addr.h` |
| HDL Coder report | `ipcore/ADRCStepperMotor_ip_v1_1/doc/FPGA_Compatible_FirstOrderADRC_ip_core_report.html` |
| Build timestamp | `0x9BB06F0F` = 2612031247 (2026-12-03 12:47) |

The previous build (`ADRCStepperMotor_ip_v1_0`, timestamp `0x9BB04834`) is
still in the IP repository. Make sure the block design instantiates **1.1**.

---

## Clocking

| Item | Value |
|---|---|
| Model base rate | 5 ns, so **`IPCORE_CLK` must be 200 MHz** |
| PWM carrier | 4000 clocks = 20 µs, **50 kHz** |
| Current loop (ADC sample, Park, d/q ADRC) | 1/4000 of base = 20 µs, **50 kHz** |
| Velocity ADRC loop | 1/80000 of base = 400 µs, **2.5 kHz** |
| Position P-loop | Combinational, evaluated at the current-loop rate |
| Encoder decoder, PWM safety gate | Every clock (200 MHz) |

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
declares multicycle paths for the slow-rate logic. It must stay in the IP's
file group. Without it the 200 MHz design is unlikely to close timing.

> [!IMPORTANT]
> **Use the same 200 MHz clock for `AXI4_Lite_ACLK` and `IPCORE_CLK`.**
> The AXI register file is clocked by `AXI4_Lite_ACLK`, and its outputs feed
> the controller (`IPCORE_CLK` domain) with no synchroniser. The telemetry
> inputs come back the same way. The register file's reset also comes from
> the `IPCORE_CLK` reset synchroniser. The generated core has no
> clock-domain crossing, so separate clocks will cause metastability and torn
> multi-bit values.

The deployed overlay in `ubuntuArm-Docker/modules/adrc_module` was built for
the earlier `adrc_axi_ctrl` IP. It provides `pl_clk0` = 20 MHz and
`pl_clk1` = 100 MHz. The block design needs a 200 MHz PL clock (either
`pl_clk` set to 200 MHz or a Clocking Wizard output), and the overlay must
be regenerated.

---

## Interfaces

### Bus and system

| Port | Dir | Width | Notes |
|---|---|---|---|
| `IPCORE_CLK` | in | 1 | Controller clock, 200 MHz. |
| `IPCORE_RESETN` | in | 1 | Active-low. Combined with the soft reset, then synchronised to `IPCORE_CLK` (2 FF). |
| `AXI4_Lite_*` | — | — | AXI4-Lite slave. 32-bit data, **16-bit address (64 KB aperture)**. Registers occupy `0x000`–`0x380`. |
| `AXI4_Lite_ACLK` | in | 1 | Must be the same clock as `IPCORE_CLK` (see *Clocking*). |
| `AXI4_Lite_ARESETN` | in | 1 | Active-low. Resets the AXI handshake state machine only. |

### External (fabric) ports

| Port | Dir | Type | Function |
|---|---|---|---|
| `adc_phase_a_input` | in | uint16 | Phase-A current ADC code, sampled at 50 kHz. |
| `adc_phase_b_input` | in | uint16 | Phase-B current ADC code, sampled at 50 kHz. |
| `enc_a_feedback` | in | 1 | Quadrature encoder channel A. **Must be synchronised in Vivado** (see *Known Limitations*). |
| `enc_b_feedback` | in | 1 | Quadrature encoder channel B. **Must be synchronised in Vivado**. |
| `measured_load` | in | uint16 | **Reserved for V2.** Not yet connected inside the controller. Tie to 0. |
| `va_out` | out | 1 | Phase-A PWM (50 kHz). Registered. 0 in reset and while halted. |
| `vb_out` | out | 1 | Phase-B PWM (50 kHz). Registered. 0 in reset and while halted. |
| `va_direction` | out | 1 | Phase-A polarity. `1` when the commanded voltage is ≤ 0. Registered. 0 in reset and while halted. |
| `vb_direction` | out | 1 | Phase-B polarity. Same behaviour as `va_direction`. |

The design expects an H-bridge per phase, driven as PWM magnitude plus
direction (sign-magnitude). It does not use complementary or centre-aligned
SVPWM. The PWM comparator is `PWM = counter < duty_counts`: a duty of 0 gives
a continuous low and a duty of 4000 gives a continuous high, with no glitch
pulses.

---

## Register Map

Byte offsets from the base address assigned in the Vivado Address Editor. The
names match `ADRCStepperMotor_ip_addr.h` (suffix `_ADRCStepperMotor_ip`
omitted).

### Control and configuration

| Offset | Name | Access | Type | Reset | Function |
|---|---|---|---|---|---|
| `0x000` | `IPCore_Reset` | W | bit 0 | 0 | Write 1 to soft-reset the whole core. Self-clearing. Reads 0. |
| `0x004` | `IPCore_Enable` | RW | bit 0 | 1 | HDL Coder clock-enable for the whole controller. **Leave at 1** (see *IPCore_Enable*). |
| `0x008` | `IPCore_Timestamp` | R | uint32 | — | Build ID `0x9BB06F0F`. |
| `0x100` | `Position_Target` | RW | sfix32_En16 | 0 | Mechanical position setpoint, radians. |
| `0x104` | `id_ref` | RW | sfix32_En20 | 0 | d-axis current reference, amps. Clamped to ±2.4 A. |
| `0x108` | `adc_phase_a_offset` | RW | uint16 [15:0] | 0 | ADC code at zero current, phase A. |
| `0x10C` | `adc_phase_b_offset` | RW | uint16 [15:0] | 0 | ADC code at zero current, phase B. |
| `0x110` | `preset_val` | RW | int32 | 0 | Encoder position preset, counts. |
| `0x114` | `preset_en` | RW | bit 0 | 0 | While 1, the position counter is forced to `preset_val`. |
| `0x118` | `elec_zero` | RW | bit 0 | 0 | While 1, the electrical-angle counter is forced to 0. |
| `0x11C` | `angle_override` | RW | uint16 [15:0] | 0 | **Reserved for V2.** No effect in this build. |
| `0x120` | `override_en` | RW | bit 0 | 0 | **Reserved for V2.** No effect in this build. |
| `0x124` | `pos_freeze` | RW | bit 0 | 0 | **Reserved for V2.** No effect in this build. |
| `0x128` | `ctrl_halt` | RW | bit 0 | **1** | 1 = halted (safe), 0 = run. See *Halt behaviour*. |
| `0x200`–`0x238` | `adrc_gains[0..14]` | W (staging) / R (active) | sfix32_En20 ×15 | 0 | Gain vector (see below). |
| `0x240` | `adrc_gains_Strobe` | W | bit 0 | — | Write 1 to apply all 15 staged gain words together. Reads 0. |

### Telemetry (read-only)

| Offset | Name | Access | Function |
|---|---|---|---|
| `0x300`–`0x340` | `telemetry[0..16]` | R | 17-word snapshot (see *Telemetry*). |
| `0x380` | `telemetry_Strobe` | W | Write 1 to capture a new snapshot into `0x300`–`0x340`. Reads 0. |

Unmapped addresses read `0x00000000`.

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

- **Readback of configuration registers.** Every configuration register reads
  back the value the controller is currently using. The exception is the
  gain vector: a read of `0x200`–`0x238` returns the **active** gains (the
  set latched by the last strobe), **not** the staging registers. A gain
  written without a strobe is therefore invisible on readback. To verify a
  gain update, write, strobe, then read back.
- **Writes must be full 32-bit words (intentional).** A write is accepted
  only when `WSTRB = 0xF`. Byte or half-word writes are silently discarded,
  and the response is still `OKAY`. The driver enforces this by doing every
  access through a single 32-bit write helper (`writel` / `iowrite32`), and
  never with `writeb`/`writew`, `memcpy_toio` or packed structs.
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
  together, set `ctrl_halt = 1` while writing them.
- **Soft reset (`0x000`) resets everything**: the controller state, every
  configuration register (gains, setpoints, offsets), and `ctrl_halt`, which
  returns to **1** (halted). `IPCore_Enable` returns to 1. The configuration
  must be rewritten afterwards.

---

## Halt Behaviour

`ctrl_halt` (`0x128`) is the run/stop control. It **resets to 1**, so the
core always comes out of power-on reset, `IPCORE_RESETN` and soft reset in
the halted state.

While `ctrl_halt = 1`:

| Block | Behaviour |
|---|---|
| PWM / direction pins | Forced to 0 by the PWM Output Safety Gate. The gate acts at 200 MHz, so the pins go low within 2 clocks (10 ns) of the register write. |
| Current ADRC (d and q) | Controller states `x1`, `x2` held at 0 (applied at the next 50 kHz sample). |
| `vd` / `vq` | Forced to 0 after the current ADRC, and the one-period delay is cleared. |
| Velocity ADRC | Controller states `x1`, `x2` held at 0 (applied at the next 2.5 kHz sample). |
| Encoder decoder | **Keeps running.** Position and electrical angle stay valid. |
| Position P-loop, ADC scaling, Park transform | Keep running. `id`/`iq` telemetry stays live. |

When `ctrl_halt` goes 1 → 0, the ADRC observers restart from zero and the PWM
gate opens. Before releasing the halt, set `Position_Target` to the current
position (read from telemetry) or preset the position. Otherwise the
position loop starts with a step error.

> [!NOTE]
> **Saturation flags can be set while halted.** The position loop and the
> ADRC output stages still evaluate during halt. A position error saturates
> the velocity command (`position_saturated`). The velocity ADRC output is
> computed from a zeroed observer but still sees the velocity error, so it
> can saturate (`iq_ref_saturated`) whenever `iq_ref` would be non-zero. The
> current ADRC outputs can saturate (`vd_saturated` / `vq_saturated`)
> **before** the vd/vq zero switch. These flags therefore show what the
> controller *would* do, not what is applied. While halted, the applied
> voltage is 0, which `vd_applied` / `vq_applied` confirm.

The power stage should still have an independent hardware enable, such as an
AXI GPIO driving the gate driver. It acts as an interlock that does not
depend on the PL being configured.

---

## Telemetry

### Snapshot protocol

HDL Coder generated a **write-triggered** snapshot, not a read-triggered one.
Reading `0x300`–`0x340` returns the contents of a shadow register bank. That
bank only changes when software writes 1 to `0x380`. To read telemetry:

1. Write `1` to `0x380` (`telemetry_Strobe`). All 17 words are captured
   together on the same clock edge, about 2 clocks after the write
   completes.
2. Read `0x300`–`0x340`.

Notes:

- Without step 1, every read returns the **same stale snapshot**. After
  reset it returns all zeros. Software must strobe before each read set.
- The snapshot stays unchanged until the next strobe, so the 17 words always
  come from a single instant, however long the reads take.
- In Linux, use `writel()` for the strobe followed by `readl()` for the
  data. Do not use the `_relaxed` variants. Device-memory ordering then
  guarantees the strobe reaches the IP before the first read.
- **Insert one dummy read between the strobe and the first data read.** The
  shadow bank updates 3 clocks after the strobe's write handshake (write
  enable register → strobe register → shadow register). The AXI slave can
  accept a read 2 clocks after that handshake, if the read is already queued
  at the interconnect. That read would latch word 0 one clock before the
  update and return the previous snapshot. Any dummy read in between, for
  example of `0x008`, closes the window. The same applies to verifying gains
  by readback after `0x240`. The `adrccontroller` driver does this in
  `adrc_strobe()`.
- If two software agents use the strobe at the same time, one can overwrite
  the other's snapshot halfway through a read. The driver must serialise
  strobe-plus-read under one lock.

### Snapshot layout

Each value is the latest sample at its own loop rate. All values are
captured at the same instant.

| Word | Offset | Name | Type | Source rate | Meaning |
|---|---|---|---|---|---|
| 0 | `0x300` | `status` | bitfield | see below | Status word. |
| 1 | `0x304` | `position_counts` | int32 | 200 MHz | Encoder position, counts (20000/rev). |
| 2 | `0x308` | `elec_count` | int32 | 200 MHz | Electrical angle counter, 0–399. |
| 3 | `0x30C` | `omega` | sfix32_En16 | 2.5 kHz | Measured mechanical speed, rad/s. |
| 4 | `0x310` | `iq_ref` | sfix32_En20 | 2.5 kHz | q-current reference from velocity ADRC, A (after the ±4.243 A clamp). |
| 5 | `0x314` | `id` | sfix32_En20 | 50 kHz | Measured d-axis current, A. |
| 6 | `0x318` | `iq` | sfix32_En20 | 50 kHz | Measured q-axis current, A. **Primary force-sensing signal.** |
| 7 | `0x31C` | `vd` | sfix32_En20 | 50 kHz | d-axis voltage command after halt zeroing, V. |
| 8 | `0x320` | `vq` | sfix32_En20 | 50 kHz | q-axis voltage command after halt zeroing, V. |
| 9 | `0x324` | `vd_applied` | sfix32_En20 | 50 kHz | d-axis voltage actually realised by the PWM quantiser, V. |
| 10 | `0x328` | `vq_applied` | sfix32_En20 | 50 kHz | q-axis voltage actually realised by the PWM quantiser, V. |
| 11 | `0x32C` | `velocity_adrc_x1` | sfix32_En16 | 2.5 kHz | Velocity ADRC state `x1`, in A (same units as `iq_ref`). |
| 12 | `0x330` | `velocity_adrc_x2` | sfix32_En16 | 2.5 kHz | Velocity ADRC state `x2`, in A. |
| 13 | `0x334` | `id_adrc_x1` | sfix32_En20 | 50 kHz | d-current ADRC state `x1`, in V (same units as `vd`). |
| 14 | `0x338` | `id_adrc_x2` | sfix32_En20 | 50 kHz | d-current ADRC state `x2`, in V. |
| 15 | `0x33C` | `iq_adrc_x1` | sfix32_En20 | 50 kHz | q-current ADRC state `x1`, in V (same units as `vq`). |
| 16 | `0x340` | `iq_adrc_x2` | sfix32_En20 | 50 kHz | q-current ADRC state `x2`, in V. |

#### What the ADRC states are

All three ADRC blocks (`MFP_ARDC_1st`, `..._1st2`, `..._1st3`) share one
structure. `x1` and `x2` are the two delay registers of a second-order
discrete controller in transfer-function form. With `r` the reference, `y`
the measurement and `ulim` the applied (limited) output, each sample computes:

```
e    = x1 − β1·y
u    = K1·r + e                      (= K1·r − β1·y + x1)
x1⁺  = x2 + γ1·ulim − β2·y − α1·e
x2⁺  = γ2·ulim − α2·e
```

Here `β`, `γ` and `α` are the `beta_*`, `gam_*` and `alpha_*` gains, and `K1`
is `K1_s_bs` or `k1_iqd_biq`. Both states are in **control-output units**:
amps for the velocity loop, volts for the current loops. They are *not*
observer estimates of speed and disturbance, so neither `x2` nor `x1` can be
read directly as a load or force estimate. `x1` is the dynamic (memory) part
of the controller output. It carries the integral-like action, including the
compensation for steady loads.

For force sensing in this build, use `iq` (measured) and `iq_ref` (what the
velocity loop asks for). An explicit disturbance estimate `ẑ₂` would need
either the ESO form of the ADRC in Simulink, or a reconstruction from these
states using the gain definitions in the model.

### Status word (word 0)

| Bit | Name | Meaning |
|---|---|---|
| 0 | `halted` | Live copy of `ctrl_halt`. |
| 1 | `position_saturated` | Velocity command clamped at ±35.5 rad/s. |
| 2 | `iq_ref_saturated` | q-current reference clamped at ±4.243 A. |
| 3 | `vd_saturated` | d-axis current ADRC output clamped (pre-halt-switch). |
| 4 | `vq_saturated` | q-axis current ADRC output clamped (pre-halt-switch). |
| 31:5 | — | Reserved, read 0. |

The saturation bits are sampled values, not sticky latches. Each one shows the
state at the last sample of its loop before the snapshot. A saturation event
between two snapshots can be missed. Bits 1–4 can be set while halted (see
*Halt Behaviour*).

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
                              Current ADRC d/q (50 kHz) ─► sat ±48 V ─► halt→0 ─► vd, vq
                              1-period delay ─► Inverse Park(θ_elec) ─► va, vb
                              PWM gen: duty = |v| / 48 V, dir = (v ≤ 0)
                              Safety gate (AND ¬ctrl_halt, registered) ─► va_out/vb_out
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
2. Read `0x008`, and check that it reads `0x9BB06F0F`. This confirms the
   bitstream and the address mapping.
3. Read `0x128`, and check that it reads `1` (halted). Read `0x004`, and
   check that it reads `1`.
4. Write `adc_phase_a_offset` and `adc_phase_b_offset`. Measure these while
   halted (telemetry `id`/`iq` with a zero offset gives the raw values).
5. Write the 15 gain words to `0x200`–`0x238`, write `1` to `0x240`, then read
   `0x200`–`0x238` back to verify.
6. Write `id_ref`. Preset the position if required (`preset_val`, then
   `preset_en` 1 → 0).
7. Align the rotor, then pulse `elec_zero` (1 → 0).
8. Strobe telemetry, read `position_counts`, and write `Position_Target` to
   match it.
9. Enable the hardware gate driver, then write `ctrl_halt = 0`.

To stop: write `ctrl_halt = 1`, then disable the hardware gate driver.

Quick check with `devmem` (substitute the real base address):

```sh
BASE=0xA0010000
devmem $((BASE+0x008)) 32                 # expect 0x9BB06F0F
devmem $((BASE+0x128)) 32                 # expect 0x1 (halted)
devmem $((BASE+0x200)) 32 0x00100000      # stage KPth = 1.0 (En20)
devmem $((BASE+0x200)) 32                 # still reads old active value (0)
devmem $((BASE+0x240)) 32 1               # apply gains
devmem $((BASE+0x200)) 32                 # now reads 0x00100000
devmem $((BASE+0x380)) 32 1               # capture telemetry
devmem $((BASE+0x300)) 32                 # status (bit 0 = halted)
devmem $((BASE+0x304)) 32                 # position_counts
```

Turning the encoder by hand and repeating the last three lines should change
`position_counts`. This verifies the whole PS↔PL path, plus the encoder
input, with no motor power applied.

---

## Known Limitations

### `IPCore_Enable` freezes the safety gate

`IPCore_Enable` (`0x004`) is generated by HDL Coder. It drives the
clock-enable of **every** register in the controller, including the PWM
Output Safety Gate's output flip-flops. Clearing it freezes the PWM pins at
whatever level they had, and **a write to `ctrl_halt` while frozen does not
reach the pins.**

Rules:

- Leave `IPCore_Enable` at 1, which is its reset value. Use `ctrl_halt` to
  stop the motor.
- If `IPCore_Enable` is used for debug single-stepping, set `ctrl_halt = 1`
  first and wait at least 2 clocks, so the pins are already low before
  freezing.
- The driver should not expose `IPCore_Enable` as a normal control.

**Scheduled for the next version.** There are two acceptable fixes:

- *Vivado (no regeneration needed):* add a registered AND stage in the block
  design between the IP's four outputs and the pins. Its second input comes
  from the gate-driver enable bit (AXI GPIO, default output 0). This stage is
  outside the IP, so `IPCore_Enable` cannot freeze it. The same bit also
  serves as the hardware interlock. It does **not** follow `ctrl_halt`
  automatically, because `ctrl_halt` is internal to the IP. The driver
  sequences the two signals: on stop it halts and then clears the GPIO, and
  on run it sets the GPIO and then releases the halt.
- *Simulink:* in the PWM Output Safety Gate, put the AND with `¬ctrl_halt`
  **after** the output register instead of before it. The halt then reaches
  the pins even while the core is frozen. The output stays glitch-free,
  because both AND inputs come from registers. Optionally, also bring
  `ctrl_halt` out as an external port so that Vivado logic can use it.

The two fixes can be combined. The current driver already refuses to release
the halt while `IPCore_Enable = 0`, and it exposes `IPCore_Enable` as
read-only.

### Unused inputs — reserved for V2

`angle_override`, `override_en`, `pos_freeze` and the external
`measured_load` port are placeholders for features planned in **V2**: open-loop
angle override for commissioning, position-loop freeze, and an external load
measurement for force-sensing calibration. In this build they are not wired
to anything. Synthesis removes their logic. Writes to them are accepted and
read back, but have no effect. Drivers should not expose them as working
controls until V2.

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

### Resolved in v1.1

| v1.0 limitation | Resolution |
|---|---|
| No readback | Configuration registers read back. The gain vector reads back the active set. |
| No telemetry | 17-word strobed telemetry snapshot at `0x300`–`0x340`, including `iq`, `iq_ref` and the ADRC controller states. |
| Controller ran from reset (`IPCore_Enable` = 1) | `ctrl_halt` resets to 1. The controller is halted until software releases it. |
| PWM pins high during reset, frozen on disable | Safety gate: outputs registered with reset value 0, and forced low while halted. |
| 5 ns PWM pulse at zero duty | Comparator changed to `counter < duty`. |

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
   `ADRCStepperMotor_ip` **v1.1**.
2. Provide a 200 MHz clock to both `IPCORE_CLK` and `AXI4_Lite_ACLK`. Drive
   both resets from a Processor System Reset on that clock.
3. Connect `AXI4_Lite` to `M_AXI_HPM0_LPD` (or FPD) via SmartConnect. The
   interconnect handles any width or clock conversion upstream of the IP.
4. Assign a 64 KB segment in the Address Editor, and record the base address
   for the overlay and driver.
5. Add 2-FF synchronisers on the encoder inputs. Add an ADC interface block
   that delivers `adc_phase_*_input`, sampled in step with the 50 kHz current
   loop. Add a gate-driver enable (AXI GPIO). Tie `measured_load` to 0.
6. Add pin constraints for the encoder, ADC, PWM, direction and enable pins
   (PMOD or RPi header on the KR260).

### Regenerating the IP

Regenerate from Simulink with HDL Workflow Advisor (IP Core Generation,
Generic Xilinx Platform). Keep *Enable readback on AXI4 slave write
registers* on, and keep the `ctrl_halt` register initial value at 1. Bump the
IP version on each regeneration. The packager script is
`prj_ip/vivado_ip_package.tcl`. In the consuming project, run Report IP Status
→ Upgrade, clear the IP cache, re-validate and regenerate output products. The
timestamp register changes on each regeneration and is a convenient check
that the deployed bitstream is current.

### Deployment

The KR260 uses the Kria accelerated-application model. Export the XSA with
bitstream, then generate the device-tree fragment. Its node will carry a
`compatible` string derived from the VLNV (expected
`xlnx,ADRCStepperMotor-ip-1.1` or similar; verify against the generated DTS).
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
| AXI readback of configuration registers | Complete (v1.1) |
| Telemetry snapshot (currents, voltages, position, ADRC states, status) | Complete (v1.1) |
| `ctrl_halt` with reset value 1, PWM safety gate | Complete (v1.1) |
| Safety gate effective while `IPCore_Enable` = 0 | Next version (Vivado gate or Simulink) |
| Block design at 200 MHz, encoder synchronisers, pin constraints, new overlay | Planned (Vivado) |
| Linux driver for v1.1 register map (`adrccontroller`) | Written, untested on hardware |
| User-space tool (unit conversion, gain files, bring-up sequence) | Planned |
| ADC interface block | Planned |
| Gate-driver enable / fault handling | Planned |
| `angle_override` / `override_en` / `pos_freeze` / `measured_load` | V2 |
| Fixed-point and gain validation against hardware | Planned |
| Explicit ADRC disturbance estimate output (ESO form or reconstruction) | Planned (Simulink) |
| Calibration of q-axis current / disturbance estimate to force | Research objective |

---

## Revision History

| Version | Date | Notes |
|---|---|---|
| 1.0 | 2026-07 | `adrc_axi_ctrl` initial packaging. 23-register map, synthetic feedback only. |
| 2.0 | 2026-12-02 | Replaced by HDL Coder IP `ADRCStepperMotor_ip` v1.0 (build 2612021300), a complete Simulink rewrite. New register map, 200 MHz multi-rate design, external encoder/ADC inputs and PWM outputs, strobed 15-element gain vector, write-only registers. |
| 2.1 | 2026-12-03 | `ADRCStepperMotor_ip` v1.1 (build 2612031247). Adds register readback, `ctrl_halt` (reset 1), PWM output safety gate, glitch-free PWM comparator, and a 17-word strobed telemetry snapshot at `0x300`–`0x380`. |

---

*SE3 Research Lab, Montana State University.*
