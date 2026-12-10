#!/usr/bin/env python3
# 1.7.0: marks every float add / subtract / multiply / divide / dot product in a SPIR-V module NoContraction
# (the same as GLSL "precise" on all of them), so no driver may fuse them into multiply-adds. Without it
# one GPU driver can compile the shader into copies that round a few results differently, and blocks
# that sit on a tie between two encodings then come out differently from run to run.
# Usage: spirv-no-contraction.py in.spv out.spv
import struct, sys

FLOAT_OPS = {
    129,  # OpFAdd
    131,  # OpFSub
    133,  # OpFMul
    136,  # OpFDiv
    141,  # OpFMod
    142,  # OpVectorTimesScalar
    143,  # OpMatrixTimesScalar
    144,  # OpVectorTimesMatrix
    145,  # OpMatrixTimesVector
    146,  # OpMatrixTimesMatrix
    148,  # OpDot
    127,  # OpFNegate
    140,  # OpFRem
}
OP_DECORATE, NO_CONTRACTION, OP_FUNCTION = 71, 42, 54
ANNOTATIONS = {71, 72, 73, 74, 75, 332, 5632, 5633}

data = open(sys.argv[1], 'rb').read()
w = list(struct.unpack('<%dI' % (len(data) // 4), data))
header, i = w[:5], 5
insts = []
while i < len(w):
    n, op = w[i] >> 16, w[i] & 0xFFFF
    insts.append(w[i:i + n]); i += n
already = {ins[1] for ins in insts if ins[0] & 0xFFFF == OP_DECORATE and ins[2] == NO_CONTRACTION}
targets, inFunc = [], False
for ins in insts:
    op = ins[0] & 0xFFFF
    if op == OP_FUNCTION: inFunc = True
    if inFunc and op in FLOAT_OPS and ins[2] not in already:
        targets.append(ins[2])   # result id (word 2: result type, result id)
last = max(k for k, ins in enumerate(insts) if ins[0] & 0xFFFF in ANNOTATIONS)
new = [[(3 << 16) | OP_DECORATE, t, NO_CONTRACTION] for t in targets]
insts = insts[:last + 1] + new + insts[last + 1:]
out = header + [x for ins in insts for x in ins]
open(sys.argv[2], 'wb').write(struct.pack('<%dI' % len(out), *out))
sys.stderr.write('NoContraction on %d float operations (%d already)\n' % (len(targets), len(already)))
