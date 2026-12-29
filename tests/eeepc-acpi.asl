/* A made-up piece of firmware for the virtual machine of tools/eeepc-vm.sh, with what matters to
 * Linux's eeepc-wmi driver on an EeePC 1015PEM (plans/acpi.md): the old device ATKD, turned off, and
 * the WMI device. Written for this test, not taken from ASUS's. Switching Bluetooth "presses" the
 * key for the display (0xCC), so that a key event can be seen without a keyboard. */
DefinitionBlock ("", "SSDT", 2, "LUNAT", "EEEPCVM", 1)
{
    Scope (\_SB)
    {
        Device (ATKD)
        {
            Name (_HID, "ASUS010")
            Method (_STA, 0, NotSerialized) { Return (Zero) }
        }
        Device (AMW0)
        {
            Name (_HID, EisaId ("PNP0C14"))
            Name (_UID, "ASUSWMI")
            Name (_WDG, Buffer ()
            {
                /* 97845ED0-4E6D-11DE-8A39-0800200C9A66, method WMBC */
                0xD0, 0x5E, 0x84, 0x97, 0x6D, 0x4E, 0xDE, 0x11, 0x8A, 0x39, 0x08, 0x00, 0x20, 0x0C, 0x9A, 0x66,
                0x42, 0x43, 0x01, 0x02,
                /* ABBC0F72-8EA1-11D1-00A0-C90629100000, event 0xD2 */
                0x72, 0x0F, 0xBC, 0xAB, 0xA1, 0x8E, 0xD1, 0x11, 0x00, 0xA0, 0xC9, 0x06, 0x29, 0x10, 0x00, 0x00,
                0xD2, 0x00, 0x01, 0x08
            })
            Name (KEYC, Zero)
            Name (WLAN, One)
            Name (BLUE, One)
            Method (WMBC, 3, Serialized)
            {
                CreateDWordField (Arg2, Zero, DEVI)
                If (Arg1 == 0x43455053) { Return (0x00010000) }     /* SPEC */
                If (Arg1 == 0x53544344)                             /* DCTS: a device's state */
                {
                    If (DEVI == 0x00010011) { Return (WLAN | 0x00010000) }
                    If (DEVI == 0x00010013) { Return (BLUE | 0x00010000) }
                    Return (Zero)
                }
                If (Arg1 == 0x53564544)                             /* DEVS: switch a device */
                {
                    CreateDWordField (Arg2, 4, VALU)
                    If (DEVI == 0x00010011) { WLAN = VALU }
                    If (DEVI == 0x00010013)
                    {
                        BLUE = VALU
                        KEYC = 0xCC
                        Notify (AMW0, 0xD2)
                    }
                    Return (One)
                }
                Return (0xFFFFFFFE)
            }
            Method (_WED, 1, NotSerialized) { Return (KEYC) }
        }
    }
}
