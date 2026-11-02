# Regenerates the shared constants before every build. See ../shared/generate_constants.py
Import("env")

import os
import sys

sys.path.insert(0, os.path.join(env["PROJECT_DIR"], "..", "shared"))

from generate_constants import generate

generate()
