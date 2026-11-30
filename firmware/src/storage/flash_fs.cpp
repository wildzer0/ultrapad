/**
 * @file flash_fs.cpp
 * @brief See flash_fs.h.
 */
#include "storage/flash_fs.h"

#include <cstdio>
#include <cstring>

#include "hardware/flash.h"
#include "hardware/sync.h"
#include "lfs.h"
#include "pico/flash.h"
#include "pico/stdlib.h"

namespace {

// The file system lives in the LAST kFsSize bytes of the flash; the firmware image is far below it.
constexpr uint32_t kFsOffset = PICO_FLASH_SIZE_BYTES - kFsSize;
constexpr uint32_t kBlock    = FLASH_SECTOR_SIZE;  // 4096

lfs_t g_lfs;
bool  g_mounted     = false;
int   g_flash_stage = 0;  // 5/6 when the last flash_safe_execute failed, with its rc below
int   g_flash_rc    = 0;
int   g_last_error  = 0;

// Static buffers: littlefs never calls malloc (LFS_NO_MALLOC).
// littlefs needs a read cache, a program cache, a lookahead bitmap and one cache per open file. They are
// all static (build flag LFS_NO_MALLOC): no heap anywhere in the firmware.
uint8_t g_read_buf[256];
uint8_t g_prog_buf[256];
alignas(4) uint8_t g_lookahead[32];
uint8_t g_file_buf[256];

// Parameters handed to the flash routines through flash_safe_execute (they take one void*).
struct FlashOp {
	uint32_t       offset;
	const uint8_t* data;
	size_t         size;
};

// Run inside flash_safe_execute(): interrupts are off on this core and the other core is paused, so
// nothing executes from flash while it is being erased/programmed.
void do_erase(void* p) {
	const FlashOp* op = static_cast<const FlashOp*>(p);
	flash_range_erase(op->offset, op->size);
}
void do_program(void* p) {
	const FlashOp* op = static_cast<const FlashOp*>(p);
	flash_range_program(op->offset, op->data, op->size);
}

// Reads are plain memory reads: the flash is memory-mapped at XIP_BASE.
int cb_read(const lfs_config*, lfs_block_t block, lfs_off_t off, void* buf, lfs_size_t size) {
	std::memcpy(buf, reinterpret_cast<const void*>(XIP_BASE + kFsOffset + block * kBlock + off), size);
	return 0;
}
// Program/erase go through flash_safe_execute with a 1 s timeout. If it fails (e.g. core 1 is not
// a lockout victim yet) the error is remembered for last_error() and littlefs gets LFS_ERR_IO.
int cb_prog(const lfs_config*, lfs_block_t block, lfs_off_t off, const void* buf, lfs_size_t size) {
	FlashOp   op{kFsOffset + block * kBlock + off, static_cast<const uint8_t*>(buf), size};
	const int rc = flash_safe_execute(do_program, &op, 1000);
	if (rc != PICO_OK) {
		g_flash_stage = 5;
		g_flash_rc    = rc;
	}
	return rc == PICO_OK ? 0 : LFS_ERR_IO;
}
int cb_erase(const lfs_config*, lfs_block_t block) {
	FlashOp   op{kFsOffset + block * kBlock, nullptr, kBlock};
	const int rc = flash_safe_execute(do_erase, &op, 1000);
	if (rc != PICO_OK) {
		g_flash_stage = 6;
		g_flash_rc    = rc;
	}
	return rc == PICO_OK ? 0 : LFS_ERR_IO;
}
// Nothing is buffered below littlefs, so there is nothing to flush.
int cb_sync(const lfs_config*) {
	return 0;
}

lfs_config g_cfg;  // filled by setup_cfg() (all other fields stay zero = littlefs defaults)

// littlefs geometry: 4 KB erase blocks, 256-byte pages, 500 erase cycles before it moves a block
// (wear levelling), small caches to save RAM.
void setup_cfg() {
	std::memset(&g_cfg, 0, sizeof(g_cfg));
	g_cfg.read             = cb_read;
	g_cfg.prog             = cb_prog;
	g_cfg.erase            = cb_erase;
	g_cfg.sync             = cb_sync;
	g_cfg.read_size        = 1;
	g_cfg.prog_size        = FLASH_PAGE_SIZE;
	g_cfg.block_size       = kBlock;
	g_cfg.block_count      = kFsSize / kBlock;
	g_cfg.block_cycles     = 500;
	g_cfg.cache_size       = 256;
	g_cfg.lookahead_size   = 32;
	g_cfg.read_buffer      = g_read_buf;
	g_cfg.prog_buffer      = g_prog_buf;
	g_cfg.lookahead_buffer = g_lookahead;
}

lfs_file_config file_cfg() {
	lfs_file_config c;
	std::memset(&c, 0, sizeof(c));
	c.buffer = g_file_buf;
	return c;
}

}  // namespace

// Mount; on a blank or corrupt area format it once and retry. Creates /profiles (fails harmlessly if present).
bool FlashFs::mount() {
	setup_cfg();
	if (lfs_mount(&g_lfs, &g_cfg) != 0) {
		if (lfs_format(&g_lfs, &g_cfg) != 0 || lfs_mount(&g_lfs, &g_cfg) != 0) return false;
	}
	lfs_mkdir(&g_lfs, "/profiles");  // fails harmlessly if it exists
	g_mounted = true;
	return true;
}

int FlashFs::read(const char* path, char* buf, size_t cap) {
	if (!g_mounted) return -1;
	lfs_file_t      f;
	lfs_file_config c = file_cfg();
	if (lfs_file_opencfg(&g_lfs, &f, path, LFS_O_RDONLY, &c) < 0) return -1;
	const lfs_ssize_t n = lfs_file_read(&g_lfs, &f, buf, cap);
	lfs_file_close(&g_lfs, &f);
	return n < 0 ? -1 : static_cast<int>(n);
}

// Why the last write failed: see flash_fs.h for the code format (stage*1000 + |error|).
int FlashFs::last_error() const {
	return g_last_error;
}

/** Record why a write failed: a flash-level failure wins over the littlefs code it caused. */
static int fail(int stage, int code) {
	if (g_flash_stage) {
		stage = g_flash_stage;
		code  = g_flash_rc;
	}
	g_last_error = stage * 1000 + (code < 0 ? -code : code);
	return g_last_error;
}

// Replace a whole file. LFS_O_TRUNC + close commits it: littlefs writes copy-on-write, so a power cut
// leaves either the old or the new content, never a mix.
bool FlashFs::write(const char* path, const char* data, size_t len) {
	g_flash_stage = 0;
	g_flash_rc    = 0;
	g_last_error  = 0;
	if (!g_mounted) {
		fail(1, 0);
		return false;
	}
	lfs_file_t      f;
	lfs_file_config c   = file_cfg();
	const int       orc = lfs_file_opencfg(&g_lfs, &f, path, LFS_O_WRONLY | LFS_O_CREAT | LFS_O_TRUNC, &c);
	if (orc < 0) {
		fail(2, orc);
		return false;
	}
	const lfs_ssize_t n  = lfs_file_write(&g_lfs, &f, data, len);
	const int         rc = lfs_file_close(&g_lfs, &f);
	if (n != static_cast<lfs_ssize_t>(len)) {
		fail(3, static_cast<int>(n));
		return false;
	}
	if (rc != 0) {
		fail(4, rc);
		return false;
	}
	return true;
}

bool FlashFs::remove(const char* path) {
	return g_mounted && lfs_remove(&g_lfs, path) == 0;
}

bool FlashFs::exists(const char* path) {
	lfs_info info;
	return g_mounted && lfs_stat(&g_lfs, path, &info) == 0;
}

int FlashFs::list(const char* dir, char (*names)[32], int max) {
	if (!g_mounted) return 0;
	lfs_dir_t d;
	if (lfs_dir_open(&g_lfs, &d, dir) < 0) return 0;
	lfs_info info;
	int      n = 0;
	while (n < max && lfs_dir_read(&g_lfs, &d, &info) > 0) {
		if (info.type != LFS_TYPE_REG) continue;
		std::snprintf(names[n++], 32, "%.31s", info.name);
	}
	lfs_dir_close(&g_lfs, &d);
	return n;
}

uint32_t FlashFs::free_bytes() {
	if (!g_mounted) return 0;
	const lfs_ssize_t used = lfs_fs_size(&g_lfs);
	if (used < 0) return 0;
	const uint32_t total = kFsSize / kBlock;
	return used >= static_cast<lfs_ssize_t>(total) ? 0 : (total - static_cast<uint32_t>(used)) * kBlock;
}
