package require qsys

set sys [file join [pwd] src hw firstSystem.qsys]
load_system $sys

set_instance_parameter_value ADC board_rev "F or newer"
set_instance_parameter_value ADC numch_ 8

save_system $sys

puts "ADC configurado para LTC2308 con 8 canales."
