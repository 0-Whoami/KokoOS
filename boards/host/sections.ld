SECTIONS
{
    .kokoos_ro : ALIGN(8) {
        INCLUDE sections_ro.ld
    }
}
INSERT AFTER .data;

SECTIONS
{
    .kokoos_bss (NOLOAD) : ALIGN(32) {
        INCLUDE sections_bss.ld
    }
    /DISCARD/ : {
        *(.discard.prio)
        *(.discard.*)
    }
}
INSERT AFTER .bss;
