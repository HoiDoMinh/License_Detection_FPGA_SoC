# 
# Usage: To re-create this platform project launch xsct with below options.
# xsct D:\Tailieucackyhoc\HK2NAM3\CSE\DOAN\clone_githup\vivado_project\license_detect\sw\design_2_wrapper\platform.tcl
# 
# OR launch xsct and run below command.
# source D:\Tailieucackyhoc\HK2NAM3\CSE\DOAN\clone_githup\vivado_project\license_detect\sw\design_2_wrapper\platform.tcl
# 
# To create the platform in a different location, modify the -out option of "platform create" command.
# -out option specifies the output directory of the platform project.

platform create -name {design_2_wrapper}\
-hw {D:\DATA\DOAN\vivado_doan\dilithium3\dilithium_project\design_2_wrapper.xsa}\
-proc {microblaze_0} -os {standalone} -out {D:/Tailieucackyhoc/HK2NAM3/CSE/DOAN/clone_githup/vivado_project/license_detect/sw}

platform write
platform generate -domains 
platform active {design_2_wrapper}
platform generate
platform active {design_2_wrapper}
platform config -updatehw {D:/DATA/DOAN/vivado_doan/dilithium3/dilithium_project/design_2_wrapper.xsa}
platform generate
platform clean
platform generate
