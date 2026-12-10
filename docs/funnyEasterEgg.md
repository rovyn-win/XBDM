# The `khoungdm` Easter egg

`khoungdm` is an undocumented XBDM command. All it does is put a fatal **E69** error on the screen. The console then stops responding until you turn it off and on again. I assume this is some sort of joke command? Interesting nonetheless, I removed this easter egg from the source code for obvious reasons.

E69 normally points to a hard drive problem. Here it's just the number the command passes.

These excerpts are from the 2012 build in Ghidra. The function names were added during analysis.

The command's entry in the command table:

```
9101ad48  91003698    name: "khoungdm"
9101ad4c  00000004    required privilege
9101ad50  910102e8    handler: HrKhoungDm
```

The handler:

```
910102f4  38600045    li  r3,0x45       ; 0x45 = 69
910102f8  48008ea1    bl  0x91019198    ; VdDisplayFatalError
```

```c
uint HrKhoungDm(char *szCommand, char *szResponse, uint cchResponse, DM_CMDCONT *pdmcc)
{
  VdDisplayFatalError(0x45);
  return 0x2da0000;
}
```
