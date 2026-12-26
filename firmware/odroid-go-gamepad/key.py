# PlatformIO: the key shared with the clock (../common/pad) made before the build, if there is none yet
import os
import subprocess
Import("env")
pad = os.path.join(env["PROJECT_DIR"], "..", "common", "pad")
subprocess.check_call(["python3", os.path.join(pad, "key.py")])
env.Append(CPPPATH=[os.path.realpath(pad), os.path.realpath(os.path.join(env["PROJECT_DIR"], "..", "..", "build", "pad"))])
