# Integracion del ADC Controller para DE1-SoC.
package require qsys

set sys [file join [pwd] src hw firstSystem.qsys]
load_system $sys

# IP oficial de Altera University Program.
add_instance ADC altera_up_avalon_adc 18.0

set_instance_parameter_value ADC board "DE1-SoC"
set_instance_parameter_value ADC board_rev "Autodetect"
set_instance_parameter_value ADC numch_ 1
set_instance_parameter_value ADC sclk_freq 12.5

# Reloj y reset.
add_connection CLK.clk ADC.clk
add_connection CLK.clk_reset ADC.reset

# Acceso directo desde Nios V.
add_connection NIOSV.data_manager ADC.adc_slave

set_connection_parameter_value \
    NIOSV.data_manager/ADC.adc_slave \
    baseAddress 0x00020200

lock_avalon_base_address ADC.adc_slave

# Exportar las senales fisicas del ADC.
add_interface adc conduit end
set_interface_property adc EXPORT_OF ADC.external_interface

save_system $sys

puts "ADC Controller integrado correctamente."
