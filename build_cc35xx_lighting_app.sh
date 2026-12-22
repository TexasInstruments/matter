source ./scripts/activate.sh
cd examples/lighting-app/ti/cc35xx
gn gen out/debug --args="ti_sysconfig_root=\"$HOME/ti/sysconfig_1.29.2\" ti_simplelink_wifi_toolbox_root=\"$HOME/ti/simplelink_wifi_toolbox_lin_4_4_14\""
ninja -C out/debug
cd -
