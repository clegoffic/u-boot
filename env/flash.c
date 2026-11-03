// SPDX-License-Identifier: GPL-2.0+
/*
 * (C) Copyright 2000-2010
 * Wolfgang Denk, DENX Software Engineering, wd@denx.de.
 *
 * (C) Copyright 2001 Sysgo Real-Time Solutions, GmbH <www.elinos.com>
 * Andreas Heppel <aheppel@sysgo.de>
 */

/* #define DEBUG */

#include <command.h>
#include <env.h>
#include <env_internal.h>
#include <log.h>
#include <asm/global_data.h>
#include <linux/stddef.h>
#include <malloc.h>
#include <search.h>
#include <errno.h>
#include <u-boot/crc.h>

DECLARE_GLOBAL_DATA_PTR;

#ifndef CONFIG_XPL_BUILD
# if defined(CONFIG_CMD_SAVEENV) && defined(CONFIG_CMD_FLASH)
#  include <flash.h>
#  define CMD_SAVEENV
# elif defined(CONFIG_ENV_ADDR_REDUND)
#  error CONFIG_ENV_ADDR_REDUND must have CONFIG_CMD_SAVEENV & CONFIG_CMD_FLASH
# endif
#endif

/* TODO(sjg@chromium.org): Figure out all these special cases */
#if (!defined(CONFIG_MICROBLAZE) && !defined(CONFIG_ARCH_ZYNQ) && \
	!defined(CONFIG_TARGET_MCCMON6) && !defined(CONFIG_TARGET_X600) && \
	!defined(CONFIG_TARGET_EDMINIV2)) || \
	!defined(CONFIG_XPL_BUILD)
#define LOADENV
#endif

#if !defined(CONFIG_TARGET_X600) || !defined(CONFIG_XPL_BUILD)
#define INITENV
#endif

#if !defined(CONFIG_ENV_ADDR_REDUND) && defined(INITENV)
#ifdef ENV_IS_EMBEDDED
static env_t *env_ptr = &embedded_environment;
#else /* ! ENV_IS_EMBEDDED */

static env_t *env_ptr = (env_t *)CONFIG_ENV_ADDR;
#endif /* ENV_IS_EMBEDDED */
#endif
static __maybe_unused env_t *flash_addr = (env_t *)CONFIG_ENV_ADDR;

/* CONFIG_ENV_ADDR is supposed to be on sector boundary */
static ulong __maybe_unused end_addr =
		CONFIG_ENV_ADDR + CONFIG_ENV_SECT_SIZE - 1;

#ifdef CONFIG_ENV_ADDR_REDUND

static env_t __maybe_unused *flash_addr_new = (env_t *)CONFIG_ENV_ADDR_REDUND;

/* CONFIG_ENV_ADDR_REDUND is supposed to be on sector boundary */
static ulong __maybe_unused end_addr_new =
		CONFIG_ENV_ADDR_REDUND + CONFIG_ENV_SECT_SIZE - 1;
#endif /* CONFIG_ENV_ADDR_REDUND */

#ifdef CMD_SAVEENV
static int env_flash_erase_write(ulong addr, env_t *env_new, char *tail_data)
{
	ulong	end = addr + CONFIG_ENV_SECT_SIZE - 1;
	int	err;

	puts("Erasing Flash...");
	debug(" %08lX ... %08lX ...", addr, end);
	if (flash_sect_erase(addr, end))
		return -EIO;

	if (env_new) {
		ulong data = addr + offsetof(env_t, data);

		puts("Writing to Flash... ");
		debug(" %08lX ... %08lX ...", data, data + ENV_SIZE);
		err = flash_write((char *)env_new, addr, CONFIG_ENV_SIZE);
		if (err) {
			flash_perror(err);
			return -EIO;
		}
	}

	if (tail_data) {
		ulong tail = CONFIG_ENV_SECT_SIZE - CONFIG_ENV_SIZE;

		debug("Restoring the rest of data to 0x%lx len 0x%lx\n",
		      addr + CONFIG_ENV_SIZE, tail);
		err = flash_write(tail_data, addr + CONFIG_ENV_SIZE, tail);
		if (err) {
			flash_perror(err);
			return -EIO;
		}
	}

	puts("done\n");

	return 0;
}

/*
 * Erase the environment sector at addr and write env_new to it, or leave
 * it erased when env_new is NULL. The rest of the sector is kept.
 */
static int env_flash_rewrite_sect(ulong addr, env_t *env_new)
{
	ulong	end = addr + CONFIG_ENV_SECT_SIZE - 1;
	char	*tail_data = NULL;
	int	rc;

	if (CONFIG_ENV_SECT_SIZE > CONFIG_ENV_SIZE &&
	    memchr_inv((void *)(addr + CONFIG_ENV_SIZE), 0xff,
		       CONFIG_ENV_SECT_SIZE - CONFIG_ENV_SIZE)) {
		ulong tail = CONFIG_ENV_SECT_SIZE - CONFIG_ENV_SIZE;

		debug("Data to save 0x%lx\n", tail);
		tail_data = malloc(tail);
		if (!tail_data) {
			printf("Unable to save the rest of sector (%lu)\n",
			       tail);
			return -ENOMEM;
		}
		memcpy(tail_data, (void *)(addr + CONFIG_ENV_SIZE), tail);
		debug("Data (start 0x%lx, len 0x%lx) saved at 0x%p\n",
		      addr + CONFIG_ENV_SIZE, tail, tail_data);
	}

	debug("Protect off %08lX ... %08lX\n", addr, end);
	if (flash_sect_protect(0, addr, end))
		rc = -EIO;
	else
		rc = env_flash_erase_write(addr, env_new, tail_data);

	free(tail_data);
	flash_sect_protect(1, addr, end);

	return rc;
}
#endif /* CMD_SAVEENV */

#ifdef CONFIG_ENV_ADDR_REDUND
#ifdef INITENV
static int env_flash_init(void)
{
	int crc1_ok = 0, crc2_ok = 0;

	uchar flag1 = flash_addr->flags;
	uchar flag2 = flash_addr_new->flags;

	ulong addr1 = (ulong)&(flash_addr->data);
	ulong addr2 = (ulong)&(flash_addr_new->data);

	crc1_ok = crc32(0, flash_addr->data, ENV_SIZE) == flash_addr->crc;
	crc2_ok =
		crc32(0, flash_addr_new->data, ENV_SIZE) == flash_addr_new->crc;

	if (crc1_ok && !crc2_ok) {
		gd->env_addr	= addr1;
		gd->env_valid	= ENV_VALID;
	} else if (!crc1_ok && crc2_ok) {
		gd->env_addr	= addr2;
		gd->env_valid	= ENV_VALID;
	} else if (!crc1_ok && !crc2_ok) {
		gd->env_valid	= ENV_INVALID;
	} else if (flag1 == ENV_REDUND_ACTIVE &&
		   flag2 == ENV_REDUND_OBSOLETE) {
		gd->env_addr	= addr1;
		gd->env_valid	= ENV_VALID;
	} else if (flag1 == ENV_REDUND_OBSOLETE &&
		   flag2 == ENV_REDUND_ACTIVE) {
		gd->env_addr	= addr2;
		gd->env_valid	= ENV_VALID;
	} else if (flag1 == flag2) {
		gd->env_addr	= addr1;
		gd->env_valid	= ENV_REDUND;
	} else if (flag1 == 0xFF) {
		gd->env_addr	= addr1;
		gd->env_valid	= ENV_REDUND;
	} else if (flag2 == 0xFF) {
		gd->env_addr	= addr2;
		gd->env_valid	= ENV_REDUND;
	} else {
		/*
		 * Unrecognized flag pair (e.g. bit-flip on NOR flash).
		 * Default to primary copy to prevent unintended pointer
		 * swap in env_flash_load().
		 */
		gd->env_addr	= addr1;
		gd->env_valid	= ENV_REDUND;
	}

	return 0;
}
#endif

#ifdef CMD_SAVEENV
static int env_flash_save(void)
{
	env_t	env_new;
	char	flag = ENV_REDUND_OBSOLETE;
	int	rc;

	rc = env_export(&env_new);
	if (rc)
		return rc;
	env_new.flags	= ENV_REDUND_ACTIVE;

	debug("Protect off %08lX ... %08lX\n", (ulong)flash_addr, end_addr);
	if (flash_sect_protect(0, (ulong)flash_addr, end_addr)) {
		rc = -EIO;
		goto done;
	}

	rc = env_flash_rewrite_sect((ulong)flash_addr_new, &env_new);
	if (rc)
		goto done;

	rc = flash_write(&flag, (ulong)&(flash_addr->flags),
			 sizeof(flash_addr->flags));
	if (rc) {
		flash_perror(rc);
		rc = -EIO;
	}
done:
	flash_sect_protect(1, (ulong)flash_addr, end_addr);
	if (rc)
		return rc;

	{
		env_t *etmp = flash_addr;
		ulong ltmp = end_addr;

		flash_addr = flash_addr_new;
		flash_addr_new = etmp;

		end_addr = end_addr_new;
		end_addr_new = ltmp;
	}

	return 0;
}
#endif /* CMD_SAVEENV */

#else /* ! CONFIG_ENV_ADDR_REDUND */

#ifdef INITENV
static int env_flash_init(void)
{
	if (crc32(0, env_ptr->data, ENV_SIZE) == env_ptr->crc) {
		gd->env_addr	= (ulong)&(env_ptr->data);
		gd->env_valid	= ENV_VALID;
		return 0;
	}

	gd->env_valid = ENV_INVALID;
	return 0;
}
#endif

#ifdef CMD_SAVEENV
static int env_flash_save(void)
{
	env_t	env_new;
	int	rc;

	rc = env_export(&env_new);
	if (rc)
		return rc;

	return env_flash_rewrite_sect((ulong)flash_addr, &env_new);
}
#endif /* CMD_SAVEENV */

#endif /* CONFIG_ENV_ADDR_REDUND */

#ifdef CMD_SAVEENV
static int env_flash_erase_copy(ulong addr)
{
	if (!memchr_inv((void *)addr, 0xff, CONFIG_ENV_SIZE))
		return 0;

	return env_flash_rewrite_sect(addr, NULL);
}

static int env_flash_erase(void)
{
#ifdef CONFIG_ENV_ADDR_REDUND
	int rc = env_flash_erase_copy((ulong)flash_addr_new);

	if (rc)
		return rc;
#endif
	return env_flash_erase_copy((ulong)flash_addr);
}
#endif /* CMD_SAVEENV */

#ifdef LOADENV
#ifdef CONFIG_ENV_ADDR_REDUND
static void env_flash_set_flag(env_t *env, ulong end, char flag)
{
	int rc;

	if (flash_sect_protect(0, (ulong)env, end))
		return;

	rc = flash_write(&flag, (ulong)&env->flags, sizeof(env->flags));
	if (rc)
		flash_perror(rc);

	flash_sect_protect(1, (ulong)env, end);
}
#endif

static int env_flash_load(void)
{
#ifdef CONFIG_ENV_ADDR_REDUND
	if (gd->env_addr != (ulong)&(flash_addr->data)) {
		env_t *etmp = flash_addr;
		ulong ltmp = end_addr;

		flash_addr = flash_addr_new;
		flash_addr_new = etmp;

		end_addr = end_addr_new;
		end_addr_new = ltmp;
	}

	if (flash_addr_new->flags != ENV_REDUND_OBSOLETE &&
	    crc32(0, flash_addr_new->data, ENV_SIZE) == flash_addr_new->crc) {
		gd->env_valid = ENV_REDUND;
		env_flash_set_flag(flash_addr_new, end_addr_new,
				   ENV_REDUND_OBSOLETE);
	}

	if (flash_addr->flags != ENV_REDUND_ACTIVE &&
	    (flash_addr->flags & ENV_REDUND_ACTIVE) == ENV_REDUND_ACTIVE &&
	    crc32(0, flash_addr->data, ENV_SIZE) == flash_addr->crc) {
		gd->env_valid = ENV_REDUND;
		env_flash_set_flag(flash_addr, end_addr, ENV_REDUND_ACTIVE);
	}

	if (gd->env_valid == ENV_REDUND)
		puts("*** Warning - some problems detected "
		     "reading environment; recovered successfully\n\n");
#endif /* CONFIG_ENV_ADDR_REDUND */

	return env_import((char *)flash_addr, 1, H_EXTERNAL);
}
#endif /* LOADENV */

U_BOOT_ENV_LOCATION(flash) = {
	.location	= ENVL_FLASH,
	ENV_NAME("Flash")
#ifdef LOADENV
	.load		= env_flash_load,
#endif
#ifdef CMD_SAVEENV
	.save		= env_save_ptr(env_flash_save),
	.erase		= ENV_ERASE_PTR(env_flash_erase),
#endif
#ifdef INITENV
	.init		= env_flash_init,
#endif
};
