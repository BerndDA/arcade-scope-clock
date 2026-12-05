# Source this: sets up the nRF Connect SDK v3.4.2 toolchain from the external drive.
#   . ./env.sh
NCS_ROOT=${NCS_ROOT:-/Volumes/mac-mini-external/nordic/ncs}
TC=$NCS_ROOT/toolchains/fa36dcc52a
export PATH="$TC/bin:$TC/usr/bin:$TC/usr/local/bin:$TC/opt/bin:$TC/opt/nanopb/generator-bin:$TC/nrfutil/bin:$TC/opt/zephyr-sdk/gnu/arm-zephyr-eabi/bin:$PATH"
export GIT_EXEC_PATH=$TC/Cellar/git/2.52.0/libexec/git-core
export GIT_TEMPLATE_DIR=$TC/Cellar/git/2.52.0/share/git-core/templates
export NRFUTIL_HOME=$TC/nrfutil/home
export ZEPHYR_TOOLCHAIN_VARIANT=zephyr/gnu
export ZEPHYR_SDK_INSTALL_DIR=$TC/opt/zephyr-sdk
export ZEPHYR_BASE=$NCS_ROOT/v3.4.2/zephyr
