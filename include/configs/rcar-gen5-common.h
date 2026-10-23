/* SPDX-License-Identifier: GPL-2.0-only */
/*
 * Copyright (C) 2025 Renesas Electronics Corporation
 */

#ifndef __RCAR_GEN5_COMMON_H
#define __RCAR_GEN5_COMMON_H

#include <asm/arch/renesas.h>

/* Console */
#define CFG_SYS_BAUDRATE_TABLE		{ 38400, 115200, 921600, 1843200, 3250000 }
#define CFG_HSCIF

/* Memory */
#define DRAM_RSV_SIZE			0x20600000
#ifdef CONFIG_RCAR_64_RSIP
#define CFG_SYS_SDRAM_BASE		0xb8400000
#else
#define CFG_SYS_SDRAM_BASE		(0x40000000 + DRAM_RSV_SIZE)
#endif
#define CFG_SYS_SDRAM_SIZE		(0x80000000u - DRAM_RSV_SIZE)
#define CFG_MAX_MEM_MAPPED		(0x80000000u - DRAM_RSV_SIZE)

/* Timer */
#if defined(CONFIG_RCAR_64_RSIP)
#define CFG_SYS_TIMER_COUNTER		(TMU_BASE + 0xc)	/* TCNT0 */
#define CFG_SYS_TIMER_RATE		(133333333 / 4)

/* HyperFlash */
#define CFG_SYS_FLASH_BANKS_LIST	{ 0x34000000 }
#define CFG_SYS_WRITE_SWAPPED_DATA

/* Environment setting */
#define CFG_EXTRA_ENV_SETTINGS						\
	"ethaddr=00:11:22:33:44:55\0"					\
	"ipaddr=192.168.1.10\0"						\
	"netmask=255.255.255.0\0"					\
	"serverip=192.168.1.1\0"					\
	"rsip_ipl_params_base=0x8c100000\0"				\
	"rsip_ipl_params_optee=0x8c100088\0"				\
	"rsip_ipl_params_uboot=0x8c100030\0"				\
	"rsip_ipl_optee_ep=0x8c400000\0"				\
	"rsip_ipl_tfa_ep=0x8c200000\0"					\
	"rsip_ipl_uboot_ep=0x8e300000\0"				\
	"rsip_ipl_params_write="					\
		"base ${rsip_ipl_params_base} ; "			\
		"mw 0x00 0 0x9e ; "	/* Clear the area */		\
		"mw 0x00 0x00300103 ; " /* type, version, size */	\
		"mw 0x20 0x${rsip_ipl_params_uboot} ; " /* U-Boot descriptor */ \
		""							\
		"base ${rsip_ipl_params_uboot} ; "			\
		"mw 0x00 0x00580101 ; " /* type, version, size */	\
		"mw 0x04 0x00000001 ; " /* attr */			\
		"mw 0x08 ${rsip_ipl_uboot_ep} ; " /* U-Boot entry point */ \
		"mw 0x10 0x000003c5 ; " /* SPSR */			\
		""							\
		"base ${rsip_ipl_params_optee} ; "			\
		"mw 0x00 0x00580201 ; " /* type, version, size */	\
		"mw 0x04 0x00000008 ; " /* attr */			\
		"mw 0x08 ${rsip_ipl_optee_ep} ; " /* OPTEE-OS entry point */ \
		"mw 0x10 0x000003c5 ; " /* SPSR */			\
		""							\
		"base 0\0"						\
	"scmi_server_fw_file=rcar5-bl2.bin\0"				\
	"rsip_ipl_scmi_server_ep=0x8c180000\0"				\
	"zephyr_fw_file=zephyr.bin\0"					\
	"tfa_fw_file=bl31.bin\0"					\
	"optee_fw_file=tee.bin\0"					\
	"uboot_fw_file=u-boot-ap.bin\0"					\
	"rsip_ipl_start_scmi_server=" /* Load and start the SCMI server firmware */ \
		"rproc init && " /* Start remoteproc */			\
		"tftp ${rsip_ipl_scmi_server_ep} ${scmi_server_fw_file} && " /* Fetch the SCMI server over TFTP */ \
		"rproc load 0 ${rsip_ipl_scmi_server_ep} ${filesize} && " /* Load the SCMI server into STCM */ \
		"rproc start 0\0" /* Start the SCMI server */		\
	"rsip_ipl_zephyr_stage=0x86000000\0"				\
	"rsip_ipl_zephyr_load=0xb0200000\0"				\
	"rsip_ipl_zephyr_ep=0x10200000\0"				\
	"rsip_ipl_boot_cr0=" /* Start Zephyr on Cortex-R52 core 0 */	\
		"tftp ${rsip_ipl_zephyr_stage} ${zephyr_fw_file} && " /* Fetch Zephyr over TFTP */ \
		"cp.b ${rsip_ipl_zephyr_stage} ${rsip_ipl_zephyr_load} ${filesize} && " /* Copy into RT-VRAM */ \
		"rproc load 1 ${rsip_ipl_zephyr_ep} ${filesize} && " /* Set R52 entry point, size unused */ \
		"setenv stdout nulldev && "				\
		"setenv stderr nulldev && "				\
		"setenv stdin nulldev && " /* Hand HSCIF1 over to Zephyr */ \
		"rproc start 1\0" /* Start Cortex-R52 core 0 */		\
	"rsip_ipl_boot_ca0=" /* TFA BL31 + OPTEE-OS + U-Boot on Cortex-A720AE core 0 */ \
		"tftp ${rsip_ipl_tfa_ep} ${tfa_fw_file} && " /* Fetch TFA BL31 over TFTP */ \
		"tftp ${rsip_ipl_optee_ep} ${optee_fw_file} && " /* Fetch OPTEE-OS over TFTP */ \
		"tftp ${rsip_ipl_uboot_ep} ${uboot_fw_file} && " /* Fetch U-Boot over TFTP */ \
		"mw.l ${rsip_ipl_params_base} 0 0x600 && " /* Zero params + cold boot-kind (stale data panics BL31) */ \
		"run rsip_ipl_params_write && " /* Descriptors for the BL32/BL33 hand-off */ \
		"rproc load 13 ${rsip_ipl_tfa_ep} 4 && " /* Set Cortex-A720AE core 0 entry point */ \
		"rproc start 13\0"	/* Start Cortex-A720AE core 0 */

#else
/* Environment setting */
#define CFG_EXTRA_ENV_SETTINGS						\
	"bootm_size=0x10000000\0"					\
	"ethaddr=00:11:22:33:44:56\0"					\
	"fdtfile=" CONFIG_DEFAULT_FDT_FILE "\0"				\
	"kernel_file=Image\0"						\
	"ramdisk_file=initramfs.cpio.gz\0"				\
	"kernel_addr_r=0x98000000\0"					\
	"ramdisk_addr_r=0x9e400000\0"					\
	"fdt_addr_r=0x9e600000\0"					\
	"bootcmd_tftp=" /* Boot Linux from the TFTP server */		\
		"tftp ${kernel_addr_r} ${kernel_file} && "		\
		"tftp ${fdt_addr_r} ${fdtfile} && "			\
		"tftp ${ramdisk_addr_r} ${ramdisk_file} && " /* Last, so filesize is the initramfs size */ \
		"booti ${kernel_addr_r} ${ramdisk_addr_r}:${filesize} ${fdt_addr_r}\0"
#endif

#endif	/* __RCAR_GEN5_COMMON_H */
