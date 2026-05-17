# 
# Usage: To re-create this platform project launch xsct with below options.
# xsct D:\Tailieucackyhoc\HK2NAM3\CSE\DOAN\clone_githup\vivado_project\license_detect\sw\license_plate_pf\platform.tcl
# 
# OR launch xsct and run below command.
# source D:\Tailieucackyhoc\HK2NAM3\CSE\DOAN\clone_githup\vivado_project\license_detect\sw\license_plate_pf\platform.tcl
# 
# To create the platform in a different location, modify the -out option of "platform create" command.
# -out option specifies the output directory of the platform project.

platform create -name {license_plate_pf}\
-hw {D:\Tailieucackyhoc\HK2NAM3\CSE\DOAN\clone_githup\vivado_project\license_detect\design_1_wrapper.xsa}\
-proc {microblaze_0} -os {standalone} -out {D:/Tailieucackyhoc/HK2NAM3/CSE/DOAN/clone_githup/vivado_project/license_detect/sw}

platform write
platform generate -domains 
platform active {license_plate_pf}
platform generate
