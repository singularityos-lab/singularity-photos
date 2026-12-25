#define _GNU_SOURCE

#include "compat.h"

typedef void *(*lr_init_fn)(unsigned int);
typedef int (*lr_path_fn)(void *, const char *);
typedef int (*lr_int_fn)(void *);
typedef void (*lr_void_fn)(void *);
typedef void (*lr_set_int_fn)(void *, int);
typedef void (*lr_set_gamma_fn)(void *, int, float);
typedef void (*lr_set_float_fn)(void *, float);
typedef void (*lr_set_user_mul_fn)(void *, int, float);
typedef float (*lr_get_mul_fn)(void *, int);
typedef float (*lr_get_rgb_cam_fn)(void *, int, int);
typedef void *(*lr_make_image_fn)(void *, int *);
typedef void (*lr_clear_mem_fn)(void *);
typedef const char *(*lr_strerror_fn)(int);
typedef const char *(*lr_version_fn)(void);
typedef void *(*lr_get_iparams_fn)(void *);

static void *libraw_module = NULL;
static int libraw_tried = 0;
static pthread_mutex_t libraw_lock = PTHREAD_MUTEX_INITIALIZER;

static struct {
    lr_init_fn init;
    lr_path_fn open_file;
    lr_int_fn unpack;
    lr_int_fn dcraw_process;
    lr_void_fn close;
    lr_set_int_fn set_output_bps;
    lr_set_gamma_fn set_gamma;
    lr_set_int_fn set_no_auto_bright;
    lr_set_int_fn set_output_color;
    lr_set_user_mul_fn set_user_mul;
    lr_set_int_fn set_highlight;
    lr_set_int_fn set_demosaic;
    lr_set_float_fn set_adjust_maximum_thr;
    lr_get_mul_fn get_cam_mul;
    lr_get_mul_fn get_pre_mul;
    lr_get_rgb_cam_fn get_rgb_cam;
    lr_make_image_fn make_mem_image;
    lr_clear_mem_fn clear_mem;
    lr_strerror_fn strerror;
    lr_version_fn version;
    lr_get_iparams_fn get_iparams;
} lr;

static int load_symbol(const char *name, void **slot)
{
    *slot = dlsym(libraw_module, name);
    return *slot != NULL;
}

int32_t photos_libraw_available(void)
{
    static const char *names[] = {
        "libraw_r.so.25", "libraw_r.so.24", "libraw_r.so.23", "libraw_r.so",
        "libraw.so.25", "libraw.so.24", "libraw.so.23", "libraw.so", NULL
    };
    pthread_mutex_lock(&libraw_lock);
    if (!libraw_tried) {
        libraw_tried = 1;
        const char *forced = getenv("SINGULARITY_PHOTOS_LIBRAW");
        if (forced != NULL && *forced != '\0')
            libraw_module = dlopen(forced, RTLD_LAZY | RTLD_LOCAL);
        for (int i = 0; libraw_module == NULL && names[i] != NULL; i++)
            libraw_module = dlopen(names[i], RTLD_LAZY | RTLD_LOCAL);
        if (libraw_module != NULL) {
            int ok = 1;
            ok &= load_symbol("libraw_init", (void **) &lr.init);
            ok &= load_symbol("libraw_open_file", (void **) &lr.open_file);
            ok &= load_symbol("libraw_unpack", (void **) &lr.unpack);
            ok &= load_symbol("libraw_dcraw_process", (void **) &lr.dcraw_process);
            ok &= load_symbol("libraw_close", (void **) &lr.close);
            ok &= load_symbol("libraw_set_output_bps", (void **) &lr.set_output_bps);
            ok &= load_symbol("libraw_set_gamma", (void **) &lr.set_gamma);
            ok &= load_symbol("libraw_set_no_auto_bright", (void **) &lr.set_no_auto_bright);
            ok &= load_symbol("libraw_set_output_color", (void **) &lr.set_output_color);
            ok &= load_symbol("libraw_set_user_mul", (void **) &lr.set_user_mul);
            ok &= load_symbol("libraw_set_highlight", (void **) &lr.set_highlight);
            ok &= load_symbol("libraw_get_cam_mul", (void **) &lr.get_cam_mul);
            ok &= load_symbol("libraw_get_pre_mul", (void **) &lr.get_pre_mul);
            ok &= load_symbol("libraw_get_rgb_cam", (void **) &lr.get_rgb_cam);
            ok &= load_symbol("libraw_dcraw_make_mem_image", (void **) &lr.make_mem_image);
            ok &= load_symbol("libraw_dcraw_clear_mem", (void **) &lr.clear_mem);
            ok &= load_symbol("libraw_strerror", (void **) &lr.strerror);
            load_symbol("libraw_set_demosaic", (void **) &lr.set_demosaic);
            load_symbol("libraw_set_adjust_maximum_thr", (void **) &lr.set_adjust_maximum_thr);
            load_symbol("libraw_version", (void **) &lr.version);
            load_symbol("libraw_get_iparams", (void **) &lr.get_iparams);
            if (!ok) {
                dlclose(libraw_module);
                libraw_module = NULL;
            }
        }
    }
    int available = libraw_module != NULL;
    pthread_mutex_unlock(&libraw_lock);
    return available;
}

uint64_t photos_libraw_version(void)
{
    if (!photos_libraw_available() || lr.version == NULL)
        return photos_text("");
    return photos_text(lr.version());
}

uint64_t photos_libraw_decode(const uint8_t *path, int32_t demosaic, int32_t *size, float *factors,
                              uint64_t make, uint64_t model, uint64_t error)
{
    float *cam_mul = factors;
    float *pre_mul = factors + 4;
    float *rgb_cam = factors + 8;
    char words[64];
    size[0] = 0;
    size[1] = 0;
    if (!photos_libraw_available()) {
        photos_say(error, "LibRaw is not available on this system");
        return 0;
    }
    void *handle = lr.init(0);
    if (handle == NULL) {
        photos_say(error, "LibRaw could not start");
        return 0;
    }
    int rc = lr.open_file(handle, (const char *) path);
    if (rc == 0)
        rc = lr.unpack(handle);
    if (rc != 0) {
        photos_say(error, lr.strerror(rc));
        lr.close(handle);
        return 0;
    }
    for (int c = 0; c < 4; c++) {
        cam_mul[c] = lr.get_cam_mul(handle, c);
        pre_mul[c] = lr.get_pre_mul(handle, c);
        lr.set_user_mul(handle, c, 1.0f);
    }
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 4; j++)
            rgb_cam[i * 4 + j] = lr.get_rgb_cam(handle, i, j);
    if (lr.get_iparams != NULL) {
        const char *ip = (const char *) lr.get_iparams(handle);
        if (ip != NULL) {
            memcpy(words, ip + 4, 63);
            words[63] = '\0';
            photos_say(make, words);
            memcpy(words, ip + 68, 63);
            words[63] = '\0';
            photos_say(model, words);
        }
    }
    lr.set_output_bps(handle, 16);
    lr.set_gamma(handle, 0, 1.0f);
    lr.set_gamma(handle, 1, 1.0f);
    lr.set_no_auto_bright(handle, 1);
    lr.set_output_color(handle, 0);
    lr.set_highlight(handle, 0);
    if (lr.set_adjust_maximum_thr != NULL)
        lr.set_adjust_maximum_thr(handle, 0.0f);
    if (lr.set_demosaic != NULL && demosaic >= 0)
        lr.set_demosaic(handle, demosaic);
    rc = lr.dcraw_process(handle);
    if (rc != 0) {
        photos_say(error, lr.strerror(rc));
        lr.close(handle);
        return 0;
    }
    int err = 0;
    unsigned char *image = lr.make_mem_image(handle, &err);
    if (image == NULL || err != 0) {
        photos_say(error, lr.strerror(err));
        lr.close(handle);
        return 0;
    }
    uint16_t h = *(uint16_t *) (image + 4);
    uint16_t w = *(uint16_t *) (image + 6);
    uint16_t colors = *(uint16_t *) (image + 8);
    uint16_t bits = *(uint16_t *) (image + 10);
    const unsigned char *data = image + 16;
    uint64_t image_run = sinty_floats_new((uint64_t) w * h * 4);
    float *out = sinty_floats_mutable_data(image_run);
    for (size_t i = 0; i < (size_t) w * h; i++) {
        for (int c = 0; c < 3; c++) {
            int sc = colors >= 3 ? c : 0;
            uint16_t v;
            if (bits == 16)
                v = ((const uint16_t *) data)[i * colors + sc];
            else
                v = (uint16_t) (data[i * colors + sc] * 257);
            out[i * 4 + c] = v / 65535.0f;
        }
        out[i * 4 + 3] = 1.0f;
    }
    lr.clear_mem(image);
    lr.close(handle);
    size[0] = w;
    size[1] = h;
    return image_run;
}
