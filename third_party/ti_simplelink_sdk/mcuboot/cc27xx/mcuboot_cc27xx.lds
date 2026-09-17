/*
 * Copyright (c) 2026, Texas Instruments Incorporated
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions
 * are met:
 *
 * *  Redistributions of source code must retain the above copyright
 *    notice, this list of conditions and the following disclaimer.
 *
 * *  Redistributions in binary form must reproduce the above copyright
 *    notice, this list of conditions and the following disclaimer in the
 *    documentation and/or other materials provided with the distribution.
 *
 * *  Neither the name of Texas Instruments Incorporated nor the names of
 *    its contributors may be used to endorse or promote products derived
 *    from this software without specific prior written permission.
 *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
 * AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO,
 * THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR
 * PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR
 * CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL,
 * EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO,
 * PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS;
 * OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR
 * OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE,
 * EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

STACKSIZE = 1024;
HEAPSIZE = 16384; /* Size of heap buffer used by HeapMem */

FLASH_BASE = DEFINED(DUAL_SLOT) ? 0x800 : 0x0;

MEMORY
{
    /* MCUBoot occupies the first 0x6000 bytes (24 KB) of internal flash.
     * Shared by CC27XXX10 and CC27XXX20 (both start app at 0x6000).
     */
    FLASH (RX)      : ORIGIN = FLASH_BASE, LENGTH = 0x6000
    /*
     * Customer Configuration Area and Bootloader Backdoor configuration in
     * flash for CC27xx (0x4E020000, NOT 0x50000000 as on CC13x4)
     */
    FLASH_CCFG (RX) : ORIGIN = 0x4E020000, LENGTH = 0x00000800
    /* Security Configuration Area (SCFG) - required for Chip Erase flashing */
    SCFG (R)        : ORIGIN = 0x4E040000, LENGTH = 0x00000400
    SRAM (RWX)      : ORIGIN = 0x20000000, LENGTH = 0x00028800
    S2RRAM (RW)     : ORIGIN = 0x40098000, LENGTH = 0x00001000
}

REGION_ALIAS("REGION_FLASH_START", FLASH);
REGION_ALIAS("REGION_TEXT", FLASH);
REGION_ALIAS("REGION_BSS", SRAM);
REGION_ALIAS("REGION_DATA", SRAM);
REGION_ALIAS("REGION_STACK", SRAM);
REGION_ALIAS("REGION_HEAP", SRAM);
REGION_ALIAS("REGION_ARM_EXIDX", FLASH);
REGION_ALIAS("REGION_ARM_EXTAB", FLASH);

SECTIONS {

    .resetVecs : {
        KEEP (*(.resetVecs))
    } > REGION_FLASH_START

    .ramVecs (NOLOAD) : ALIGN(1024){
        KEEP (*(.ramVecs))
    } > REGION_DATA

    /*
     * UDMALPF3_CONFIG_BASE below must match UDMALPF3_CONFIG_BASE defined
     * by ti/drivers/dma/UDMALPF3.h
     * The user is allowed to change UDMALPF3_CONFIG_BASE to move it away from
     * the default address 0x2000_0400, but remember it must be 1024 bytes aligned.
     */
    UDMALPF3_CONFIG_BASE = 0x20000400;

    /*
     * Define absolute addresses for the DMA channels.
     * DMA channels must always be allocated at a fixed offset from the DMA base address.
     * --------- DO NOT MODIFY -----------
     */
    DMA_CHANNEL0_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x000);
    DMA_CHANNEL1_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x010);
    DMA_CHANNEL2_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x020);
    DMA_CHANNEL3_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x030);
    DMA_CHANNEL4_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x040);
    DMA_CHANNEL5_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x050);
    DMA_CHANNEL6_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x060);
    DMA_CHANNEL7_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x070);
    DMA_CHANNEL8_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x080);
    DMA_CHANNEL9_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x090);
    DMA_CHANNEL10_CONTROL_TABLE_ENTRY_ADDRESS = (UDMALPF3_CONFIG_BASE + 0x0A0);
    DMA_CHANNEL11_CONTROL_TABLE_ENTRY_ADDRESS = (UDMALPF3_CONFIG_BASE + 0x0B0);

    DMA_CHANNEL0_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x100);
    DMA_CHANNEL1_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x110);
    DMA_CHANNEL2_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x120);
    DMA_CHANNEL3_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x130);
    DMA_CHANNEL4_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x140);
    DMA_CHANNEL5_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x150);
    DMA_CHANNEL6_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x160);
    DMA_CHANNEL7_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x170);
    DMA_CHANNEL8_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x180);
    DMA_CHANNEL9_ALT_CONTROL_TABLE_ENTRY_ADDRESS  = (UDMALPF3_CONFIG_BASE + 0x190);
    DMA_CHANNEL10_ALT_CONTROL_TABLE_ENTRY_ADDRESS = (UDMALPF3_CONFIG_BASE + 0x1A0);
    DMA_CHANNEL11_ALT_CONTROL_TABLE_ENTRY_ADDRESS = (UDMALPF3_CONFIG_BASE + 0x1B0);

    .text : {
        CREATE_OBJECT_SYMBOLS
        *(.text)
        *(.text.*)
        . = ALIGN(0x4);
        KEEP (*(.ctors))
        . = ALIGN(0x4);
        KEEP (*(.dtors))
        . = ALIGN(0x4);
        __init_array_start = .;
        KEEP (*(.init_array*))
        __init_array_end = .;
        *(.init)
        *(.fini*)
    } > REGION_TEXT AT> REGION_TEXT

    PROVIDE (__etext = .);
    PROVIDE (_etext = .);
    PROVIDE (etext = .);

    .rodata : {
        *(.rodata)
        *(.rodata.*)
    } > REGION_TEXT AT> REGION_TEXT

    .data : ALIGN(4) {
        _data = .;
        __data_load__ = LOADADDR (.data);
        __data_start__ = .;
        *(.data)
        *(.data.*)
        _edata = .;
        . = ALIGN (4);
        __data_end__ = .;
    } > REGION_DATA AT> REGION_TEXT
    _ldata = LOADADDR(.data);

    .ARM.exidx : {
        __exidx_start = .;
        *(.ARM.exidx* .gnu.linkonce.armexidx.*)
        __exidx_end = .;
    } > REGION_ARM_EXIDX AT> REGION_ARM_EXIDX

    .ARM.extab : {
        *(.ARM.extab* .gnu.linkonce.armextab.*)
    } > REGION_ARM_EXTAB AT> REGION_ARM_EXTAB

    .ccfg : {
        KEEP (*(.ccfg))
    } > FLASH_CCFG AT> FLASH_CCFG

    .scfg : {
        KEEP (*(.scfg))
    } > SCFG

    .bss : {
        __bss_start__ = .;
        *(.shbss)
        *(.bss)
        *(.bss.*)
        *(COMMON)
        . = ALIGN (4);
        _ebss = .;
        __bss_end__ = .;
    } > REGION_BSS AT> REGION_BSS
    _bss = LOADADDR(.bss);

    .s2rram (NOLOAD) : {
        *(.s2rram)
    } > S2RRAM AT> S2RRAM

    .heap : {
        __heap_start__ = .;
        end = __heap_start__;
        _end = end;
        __end = end;
        . = . + HEAPSIZE;
        KEEP(*(.heap))
        __heap_end__ = .;
        __HeapLimit = __heap_end__;
    } > REGION_HEAP AT> REGION_HEAP

    .stack (NOLOAD) : ALIGN(0x8) {
        _stack = .;
        __stack = .;
        KEEP(*(.stack))
        . += STACKSIZE;
        _stack_end = .;
        __stack_end = .;
        _estack = .;
    } > REGION_STACK AT> REGION_STACK
}
