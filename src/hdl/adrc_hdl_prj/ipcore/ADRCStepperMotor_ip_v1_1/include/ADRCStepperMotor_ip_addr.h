/*
 * File Name:         /tmp/adrc_hdl_prj/ipcore/ADRCStepperMotor_ip_v1_1/include/ADRCStepperMotor_ip_addr.h
 * Description:       C Header File
 * Created:           2026-12-03 12:47:40
*/

#ifndef ADRCSTEPPERMOTOR_IP_H_
#define ADRCSTEPPERMOTOR_IP_H_

#define  IPCore_Reset_ADRCStepperMotor_ip              0x0  //write 0x1 to bit 0 to reset IP core
#define  IPCore_Enable_ADRCStepperMotor_ip             0x4  //enabled (by default) when bit 0 is 0x1
#define  IPCore_Timestamp_ADRCStepperMotor_ip          0x8  //contains unique IP timestamp (yymmddHHMM): 2612031247
#define  Position_Target_Data_ADRCStepperMotor_ip      0x100  //data register for Inport Position Target
#define  id_ref_Data_ADRCStepperMotor_ip               0x104  //data register for Inport id_ref
#define  adc_phase_a_offset_Data_ADRCStepperMotor_ip   0x108  //data register for Inport adc_phase_a_offset
#define  adc_phase_b_offset_Data_ADRCStepperMotor_ip   0x10C  //data register for Inport adc_phase_b_offset
#define  preset_val_Data_ADRCStepperMotor_ip           0x110  //data register for Inport preset_val
#define  preset_en_Data_ADRCStepperMotor_ip            0x114  //data register for Inport preset_en
#define  elec_zero_Data_ADRCStepperMotor_ip            0x118  //data register for Inport elec_zero
#define  angle_override_Data_ADRCStepperMotor_ip       0x11C  //data register for Inport angle_override
#define  override_en_Data_ADRCStepperMotor_ip          0x120  //data register for Inport override_en
#define  pos_freeze_Data_ADRCStepperMotor_ip           0x124  //data register for Inport pos_freeze
#define  ctrl_halt_Data_ADRCStepperMotor_ip            0x128  //data register for Inport ctrl_halt
#define  adrc_gains_Data_ADRCStepperMotor_ip           0x200  //data register for Inport adrc_gains. Vector with 15 elements. Register is split across a total of 15 addresses, last address is 0x238.
#define  adrc_gains_Strobe_ADRCStepperMotor_ip         0x240  //strobe register for port adrc_gains
#define  telemetry_Data_ADRCStepperMotor_ip            0x300  //data register for Outport telemetry. Vector with 17 elements. Register is split across a total of 17 addresses, last address is 0x340.
#define  telemetry_Strobe_ADRCStepperMotor_ip          0x380  //strobe register for port telemetry

#endif /* ADRCSTEPPERMOTOR_IP_H_ */
