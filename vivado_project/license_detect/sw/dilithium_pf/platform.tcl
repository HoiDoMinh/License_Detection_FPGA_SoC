# 
# Usage: To re-create this platform project launch xsct with below options.
# xsct D:\Tailieucackyhoc\HK2NAM3\CSE\DOAN\clone_githup\vivado_project\license_detect\sw\dilithium_pf\platform.tcl
# 
# OR launch xsct and run below command.
# source D:\Tailieucackyhoc\HK2NAM3\CSE\DOAN\clone_githup\vivado_project\license_detect\sw\dilithium_pf\platform.tcl
# 
# To create the platform in a different location, modify the -out option of "platform create" command.
# -out option specifies the output directory of the platform project.

platform create -name {dilithium_pf}\
-hw {D:\DATA\DOAN\vivado_doan\dilithium3\dilithium_project\axis_project.xsa}\
-proc {microblaze_0} -os {standalone} -out {D:/Tailieucackyhoc/HK2NAM3/CSE/DOAN/clone_githup/vivado_project/license_detect/sw}

platform write
platform generate -domains 
platform active {dilithium_pf}
platform generate
platform config -updatehw {D:/DATA/DOAN/vivado_doan/dilithium3/dilithium_project/axis_project.xsa}
platform clean
platform generate
platform config -updatehw {D:/DATA/DOAN/vivado_doan/dilithium3/dilithium_project/axis_project.xsa}
platform generate -domains 
platform active {dilithium_pf}
platform config -updatehw {D:/DATA/DOAN/vivado_doan/dilithium3/dilithium_project/axis_project.xsa}
platform clean
platform generate
catch {platform remove test1_pf}
