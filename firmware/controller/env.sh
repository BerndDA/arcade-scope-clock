# Source this: sets up the Pico SDK 2.3.1 toolchain from the external drive.
#   . ./env.sh
# Same layout as the Raspberry Pi Pico VS Code extension; ~/.pico-sdk links to the drive,
# so the extension finds it too.
PICO_ROOT=${PICO_ROOT:-/Volumes/mac-mini-external/pico-sdk}
[ -d "$PICO_ROOT/sdk" ] || { echo "env.sh: $PICO_ROOT not found (external drive not mounted?)"; return 1; }
export PICO_SDK_PATH=$PICO_ROOT/sdk/2.3.1
export PICO_TOOLCHAIN_PATH=$PICO_ROOT/toolchain/15_2_Rel1
export PICO_BOARD=pico2_w
export pioasm_DIR=$PICO_ROOT/tools/2.3.1/pioasm
export picotool_DIR=$PICO_ROOT/picotool/2.3.1/picotool
export PATH="$PICO_TOOLCHAIN_PATH/bin:$picotool_DIR:$PICO_ROOT/ninja/v1.13.2:$PATH"
export CMAKE_GENERATOR=Ninja
