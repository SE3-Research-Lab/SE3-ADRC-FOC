# Multicycle constraints for clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o0
set enbregcell [get_cells -hier -filter {mcp_info=="Stepper_Motor_FOC_Controller_tc.u1_d4000_o0"}]
set enbregnet [get_nets -of_objects [get_pins -of_objects $enbregcell -filter {DIRECTION == OUT}]]
set reglist1 [get_cells -of [filter [all_fanout -flat -endpoints_only $enbregnet] IS_ENABLE]]
set_multicycle_path 4000 -setup -from $reglist1 -to $reglist1 -quiet
set_multicycle_path 3999 -hold -from $reglist1 -to $reglist1 -quiet

# Multicycle constraints for clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o1
set enbregcell [get_cells -hier -filter {mcp_info=="Stepper_Motor_FOC_Controller_tc.u1_d4000_o1"}]
set enbregnet [get_nets -of_objects [get_pins -of_objects $enbregcell -filter {DIRECTION == OUT}]]
set reglist2 [get_cells -of [filter [all_fanout -flat -endpoints_only $enbregnet] IS_ENABLE]]
set_multicycle_path 4000 -setup -from $reglist2 -to $reglist2 -quiet
set_multicycle_path 3999 -hold -from $reglist2 -to $reglist2 -quiet

# Multicycle constraints for clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o0
set enbregcell [get_cells -hier -filter {mcp_info=="Stepper_Motor_FOC_Controller_tc.u1_d80000_o0"}]
set enbregnet [get_nets -of_objects [get_pins -of_objects $enbregcell -filter {DIRECTION == OUT}]]
set reglist3 [get_cells -of [filter [all_fanout -flat -endpoints_only $enbregnet] IS_ENABLE]]
set_multicycle_path 80000 -setup -from $reglist3 -to $reglist3 -quiet
set_multicycle_path 79999 -hold -from $reglist3 -to $reglist3 -quiet

# Multicycle constraints for clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o1
set enbregcell [get_cells -hier -filter {mcp_info=="Stepper_Motor_FOC_Controller_tc.u1_d80000_o1"}]
set enbregnet [get_nets -of_objects [get_pins -of_objects $enbregcell -filter {DIRECTION == OUT}]]
set reglist4 [get_cells -of [filter [all_fanout -flat -endpoints_only $enbregnet] IS_ENABLE]]
set_multicycle_path 80000 -setup -from $reglist4 -to $reglist4 -quiet
set_multicycle_path 79999 -hold -from $reglist4 -to $reglist4 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o1 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o0
set_multicycle_path 3999 -setup -from $reglist2 -to $reglist1 -quiet
set_multicycle_path 3998 -hold -from $reglist2 -to $reglist1 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o0 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o0
set_multicycle_path 4000 -setup -from $reglist3 -to $reglist1 -quiet
set_multicycle_path 3999 -hold -from $reglist3 -to $reglist1 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o0 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o0
set_multicycle_path 4000 -setup -from $reglist1 -to $reglist3 -quiet
set_multicycle_path 3999 -hold -from $reglist1 -to $reglist3 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o1 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o0
set_multicycle_path 3999 -setup -from $reglist4 -to $reglist1 -quiet
set_multicycle_path 3998 -hold -from $reglist4 -to $reglist1 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o1 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o0
set_multicycle_path 3999 -setup -from $reglist2 -to $reglist3 -quiet
set_multicycle_path 3998 -hold -from $reglist2 -to $reglist3 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o1 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o1
set_multicycle_path 4000 -setup -from $reglist4 -to $reglist2 -quiet
set_multicycle_path 3999 -hold -from $reglist4 -to $reglist2 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d4000_o1 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o1
set_multicycle_path 4000 -setup -from $reglist2 -to $reglist4 -quiet
set_multicycle_path 3999 -hold -from $reglist2 -to $reglist4 -quiet

# Multicycle constraints from clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o1 to clock enable: Stepper_Motor_FOC_Controller_tc.u1_d80000_o0
set_multicycle_path 79999 -setup -from $reglist4 -to $reglist3 -quiet
set_multicycle_path 79998 -hold -from $reglist4 -to $reglist3 -quiet

