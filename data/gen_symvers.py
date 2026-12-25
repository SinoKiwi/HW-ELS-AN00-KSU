#!/usr/bin/env python3
"""从 P40 内核镜像解析 __ksymtab/__ksymtab_gpl + __kcrctab/__kcrctab_gpl，
生成标准 Module.symvers（格式：0xCRC<TAB>name<TAB>vmlinux<TAB>EXPORT_SYMBOL[_GPL]）。

原理：
  struct kernel_symbol { s32 value_offset; s32 name_offset; s32 namespace_offset; }  (12B)
  value = (u64)&sym->value_offset + value_offset
  name  = (char *)&sym->name_offset + name_offset
  __kcrctab[i] = u32 CRC，与 __ksymtab[i] 一一对应
"""
import sys, struct
sys.path.insert(0, '/root/workspace')
from vmlinux_to_elf.core.kallsyms import KallsymsFinder

IMG = '/tmp/p40_Image.bin'
BASE = 0xffffffc010000000

def main():
    data = open(IMG, 'rb').read()
    kf = KallsymsFinder(data, 64)
    syms = {}
    for s in kf.symbols:
        syms[s.name] = s.virtual_address
    def va2off(va):
        return va - BASE
    out = []
    total = 0
    for (ks, kc, tag) in (('__start___ksymtab', '__start___kcrctab', 'EXPORT_SYMBOL'),
                          ('__start___ksymtab_gpl', '__start___kcrctab_gpl', 'EXPORT_SYMBOL_GPL')):
        ks_stop = ks.replace('__start', '__stop')
        if ks not in syms or ks_stop not in syms or kc not in syms:
            print(f"[-] missing section symbols for {tag}", file=sys.stderr)
            continue
        a = syms[ks]; b = syms[ks_stop]
        n = (b - a) // 12
        c = syms[kc]
        print(f"[+] {tag}: {hex(a)}..{hex(b)} = {n} entries, crctab={hex(c)}")
        for i in range(n):
            eoff = va2off(a + i * 12)
            vo, no, nso = struct.unpack_from('<iii', data, eoff)
            name_va = (a + i * 12 + 4) + no
            noff = va2off(name_va)
            end = data.find(b'\x00', noff, noff + 256)
            if end < 0: continue
            name = data[noff:end].decode('latin1')
            crc = struct.unpack_from('<I', data, va2off(c + i * 4))[0]
            out.append(f"0x{crc:08x}\t{name}\tvmlinux\t{tag}")
            total += 1
    open('/root/workspace/p40-sukisu-nova/data/Module.symvers', 'w').write('\n'.join(out) + '\n')
    print(f"[+] total {total} symbols -> data/Module.symvers")

if __name__ == '__main__':
    main()
