// ESP-IDF VFS at "/mp" that forwards to MicroPython's VFS.
//
// Pyxel's Rust core opens files with std::fs (newlib open/read/lseek/fstat),
// but the microSD card and the flash filesystem are mounted by MicroPython
// (its own FAT/littlefs drivers, not ESP-IDF's). "/mp/sd/game/res.pyxres" is
// MicroPython's "/sd/game/res.pyxres". Read-only use (pyxel.load) is the goal;
// writing works for simple cases too.
//
// Only call into this from the MicroPython task (it runs Python file objects).
#include <errno.h>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>

#include "esp_vfs.h"
#include "esp_log.h"

#include "py/runtime.h"
#include "py/stream.h"
#include "py/objstr.h"
#include "extmod/vfs.h"

#define BRIDGE_FILES 8

MP_REGISTER_ROOT_POINTER(mp_obj_t pyxel_vfs_files[8]);
#define FILES (MP_STATE_VM(pyxel_vfs_files))

static int exc_errno(mp_obj_t exc) {
    if (mp_obj_is_subclass_fast(MP_OBJ_FROM_PTR(mp_obj_get_type(exc)), MP_OBJ_FROM_PTR(&mp_type_OSError))) {
        mp_obj_t args = mp_obj_exception_get_value(exc);
        if (mp_obj_is_small_int(args)) {
            return MP_OBJ_SMALL_INT_VALUE(args);
        }
    }
    return EIO;
}

static mp_obj_t file_of(int fd) {
    if (fd < 0 || fd >= BRIDGE_FILES || FILES[fd] == MP_OBJ_NULL) {
        return MP_OBJ_NULL;
    }
    return FILES[fd];
}

static int br_open(const char *path, int flags, int mode) {
    (void)mode;
    int fd = -1;
    for (int i = 0; i < BRIDGE_FILES; i++) {
        if (FILES[i] == MP_OBJ_NULL) {
            fd = i;
            break;
        }
    }
    if (fd < 0) {
        errno = ENFILE;
        return -1;
    }
    const char *m = "rb";
    int acc = flags & O_ACCMODE;
    if (acc != O_RDONLY) {
        if (flags & O_APPEND) {
            m = "ab";
        } else if (flags & O_TRUNC) {
            m = (acc == O_RDWR) ? "w+b" : "wb";
        } else {
            m = "r+b";
        }
    }
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_obj_t args[2] = { mp_obj_new_str_from_cstr(path), mp_obj_new_str_from_cstr(m) };
        mp_map_t kw;
        mp_map_init(&kw, 0);
        FILES[fd] = mp_vfs_open(2, args, &kw);
        nlr_pop();
        return fd;
    } else {
        errno = exc_errno(MP_OBJ_FROM_PTR(nlr.ret_val));
        return -1;
    }
}

static ssize_t br_read(int fd, void *dst, size_t size) {
    mp_obj_t f = file_of(fd);
    if (f == MP_OBJ_NULL) {
        errno = EBADF;
        return -1;
    }
    int err = 0;
    mp_uint_t n = mp_stream_rw(f, dst, size, &err, MP_STREAM_RW_READ);
    if (err && n == 0) {
        errno = err;
        return -1;
    }
    return (ssize_t)n;
}

static ssize_t br_write(int fd, const void *src, size_t size) {
    mp_obj_t f = file_of(fd);
    if (f == MP_OBJ_NULL) {
        errno = EBADF;
        return -1;
    }
    int err = 0;
    mp_uint_t n = mp_stream_rw(f, (void *)src, size, &err, MP_STREAM_RW_WRITE);
    if (err && n == 0) {
        errno = err;
        return -1;
    }
    return (ssize_t)n;
}

static off_t br_lseek(int fd, off_t off, int whence) {
    mp_obj_t f = file_of(fd);
    if (f == MP_OBJ_NULL) {
        errno = EBADF;
        return -1;
    }
    int err = 0;
    mp_off_t r = mp_stream_seek(f, off, whence, &err);
    if (r == (mp_off_t)-1) {
        errno = err ? err : EINVAL;
        return -1;
    }
    return (off_t)r;
}

static int br_close(int fd) {
    mp_obj_t f = file_of(fd);
    if (f == MP_OBJ_NULL) {
        errno = EBADF;
        return -1;
    }
    FILES[fd] = MP_OBJ_NULL;
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_stream_close(f);
        nlr_pop();
        return 0;
    }
    errno = EIO;
    return -1;
}

static int br_fstat(int fd, struct stat *st) {
    mp_obj_t f = file_of(fd);
    if (f == MP_OBJ_NULL) {
        errno = EBADF;
        return -1;
    }
    int err = 0;
    mp_off_t cur = mp_stream_seek(f, 0, SEEK_CUR, &err);
    mp_off_t end = mp_stream_seek(f, 0, SEEK_END, &err);
    mp_stream_seek(f, cur, SEEK_SET, &err);
    memset(st, 0, sizeof(*st));
    st->st_mode = S_IFREG | 0666;
    st->st_size = end < 0 ? 0 : end;
    return 0;
}

static int br_stat(const char *path, struct stat *st) {
    nlr_buf_t nlr;
    if (nlr_push(&nlr) == 0) {
        mp_obj_t t = mp_vfs_stat(mp_obj_new_str_from_cstr(path));
        size_t n;
        mp_obj_t *items;
        mp_obj_get_array(t, &n, &items);
        memset(st, 0, sizeof(*st));
        mp_int_t mode = n > 0 ? mp_obj_get_int(items[0]) : 0;
        st->st_mode = (mode & 0x4000) ? (S_IFDIR | 0777) : (S_IFREG | 0666);
        st->st_size = n > 6 ? mp_obj_get_int(items[6]) : 0;
        nlr_pop();
        return 0;
    } else {
        errno = exc_errno(MP_OBJ_FROM_PTR(nlr.ret_val));
        return -1;
    }
}

void pyxel_vfs_bridge_register(void) {
    static bool done;
    if (done) {
        return;
    }
    static const esp_vfs_t vfs = {
        .flags = ESP_VFS_FLAG_DEFAULT,
        .open = br_open,
        .read = br_read,
        .write = br_write,
        .lseek = br_lseek,
        .close = br_close,
        .fstat = br_fstat,
        .stat = br_stat,
    };
    for (int i = 0; i < BRIDGE_FILES; i++) {
        FILES[i] = MP_OBJ_NULL;
    }
    esp_err_t err = esp_vfs_register("/mp", &vfs, NULL);
    if (err != ESP_OK) {
        ESP_LOGE("pyxel_vfs", "esp_vfs_register: %d", (int)err);
    }
    done = true;
}
