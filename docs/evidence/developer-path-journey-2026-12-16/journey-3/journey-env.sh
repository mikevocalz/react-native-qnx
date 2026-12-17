source ~/qnx800/qnxsdp-env.sh >/dev/null
export QT_PUBLIC_ROOT=~/qt-6.12.0-public QT_PUBLIC_BUILD=~/qt-6.12.0-public/build QNX_SDP=~/qnx800
export RNQNX_QT_QNX=$QT_PUBLIC_BUILD/qnx-build/qtbase
export RNQNX_QT_HOST=$QT_PUBLIC_BUILD/host-build/qtbase
B=qnxuser@192.168.2.2
K=~/.ssh/qnx-pi400
cd ~/react-native-qnx
