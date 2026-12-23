#define _GNU_SOURCE
#include "compat.h"

#include <stdatomic.h>
#include <unistd.h>

#include <gphoto2/gphoto2.h>

typedef struct
{
  Camera *camera;
  GPContext *context;
  pthread_mutex_t lock;
  atomic_int uses;
} photos_camera;

static photos_camera *
camera_of (uint64_t handle)
{
  return (photos_camera *) (uintptr_t) handle;
}

static void
say_code (uint64_t problem, int code)
{
  photos_say (problem, gp_result_as_string (code));
}

static char *
joined (const char *folder, const char *name)
{
  size_t length = strlen (folder);
  char *path = NULL;

  while (length > 0 && folder[length - 1] == '/')
    length--;
  if (asprintf (&path, "%.*s/%s", (int) length, folder, name) < 0)
    return NULL;
  return path;
}

uint64_t
photos_camera_list (void)
{
  uint64_t run = sinty_octets_new (0);
  GPContext *context = gp_context_new ();
  CameraList *list = NULL;
  int n, i;

  if (gp_list_new (&list) < GP_OK)
    {
      gp_context_unref (context);
      return run;
    }
  n = gp_camera_autodetect (list, context);
  for (i = 0; i < n; i++)
    {
      const char *parts[2] = { NULL, NULL };
      int k;

      gp_list_get_name (list, i, &parts[0]);
      gp_list_get_value (list, i, &parts[1]);
      for (k = 0; k < 2; k++)
        {
          if (parts[k] != NULL)
            sinty_octets_append (run, (const uint8_t *) parts[k], strlen (parts[k]));
          sinty_octets_append (run, (const uint8_t *) "\n", 1);
        }
    }
  gp_list_free (list);
  gp_context_unref (context);
  return run;
}

uint64_t
photos_camera_open (const char *model, const char *port, uint64_t problem)
{
  photos_camera *c = calloc (1, sizeof (photos_camera));
  CameraAbilitiesList *abilities = NULL;
  GPPortInfoList *ports = NULL;
  CameraAbilities a;
  GPPortInfo info;
  int r, i;

  pthread_mutex_init (&c->lock, NULL);
  atomic_init (&c->uses, 1);
  c->context = gp_context_new ();
  if ((r = gp_camera_new (&c->camera)) < GP_OK)
    goto fail;
  if ((r = gp_abilities_list_new (&abilities)) < GP_OK)
    goto fail;
  if ((r = gp_abilities_list_load (abilities, c->context)) < GP_OK)
    goto fail;
  if ((i = gp_abilities_list_lookup_model (abilities, model)) < GP_OK)
    {
      r = i;
      goto fail;
    }
  gp_abilities_list_get_abilities (abilities, i, &a);
  gp_camera_set_abilities (c->camera, a);
  if ((r = gp_port_info_list_new (&ports)) < GP_OK)
    goto fail;
  if ((r = gp_port_info_list_load (ports)) < GP_OK)
    goto fail;
  if ((i = gp_port_info_list_lookup_path (ports, port)) < GP_OK)
    {
      r = i;
      goto fail;
    }
  gp_port_info_list_get_info (ports, i, &info);
  gp_camera_set_port_info (c->camera, info);
  if ((r = gp_camera_init (c->camera, c->context)) < GP_OK)
    goto fail;
  gp_abilities_list_free (abilities);
  gp_port_info_list_free (ports);
  return (uint64_t) (uintptr_t) c;
fail:
  say_code (problem, r);
  if (abilities != NULL)
    gp_abilities_list_free (abilities);
  if (ports != NULL)
    gp_port_info_list_free (ports);
  if (c->camera != NULL)
    gp_camera_unref (c->camera);
  gp_context_unref (c->context);
  pthread_mutex_destroy (&c->lock);
  free (c);
  return 0;
}

void
photos_camera_hold (uint64_t handle)
{
  if (handle != 0)
    atomic_fetch_add (&camera_of (handle)->uses, 1);
}

void
photos_camera_release (uint64_t handle)
{
  photos_camera *c = camera_of (handle);

  if (c == NULL || atomic_fetch_sub (&c->uses, 1) != 1)
    return;
  gp_camera_exit (c->camera, c->context);
  gp_camera_unref (c->camera);
  gp_context_unref (c->context);
  pthread_mutex_destroy (&c->lock);
  free (c);
}

static int
fetch (photos_camera *c, const char *folder, const char *name, const char *dest_dir, uint64_t saved)
{
  CameraFile *file = NULL;
  char *target = joined (dest_dir, name);
  const char *dot = strrchr (name, '.');
  int stem = dot != NULL ? (int) (dot - name) : (int) strlen (name);
  int r, n = 2;

  while (target != NULL && access (target, F_OK) == 0)
    {
      char *numbered = NULL;

      free (target);
      target = NULL;
      if (asprintf (&numbered, "%.*s-%d%s", stem, name, n++, dot != NULL ? dot : "") < 0)
        return GP_ERROR_NO_MEMORY;
      target = joined (dest_dir, numbered);
      free (numbered);
    }
  if (target == NULL)
    return GP_ERROR_NO_MEMORY;
  if ((r = gp_file_new (&file)) < GP_OK)
    {
      free (target);
      return r;
    }
  r = gp_camera_file_get (c->camera, folder, name, GP_FILE_TYPE_NORMAL, file, c->context);
  if (r >= GP_OK)
    r = gp_file_save (file, target);
  gp_file_unref (file);
  if (r >= GP_OK)
    photos_say (saved, target);
  free (target);
  return r;
}

int32_t
photos_camera_capture (uint64_t handle, const char *dest_dir, uint64_t saved, uint64_t problem)
{
  photos_camera *c = camera_of (handle);
  CameraFilePath path;
  int r;

  memset (&path, 0, sizeof (path));
  pthread_mutex_lock (&c->lock);
  r = gp_camera_capture (c->camera, GP_CAPTURE_IMAGE, &path, c->context);
  if (r >= GP_OK)
    r = fetch (c, path.folder, path.name, dest_dir, saved);
  pthread_mutex_unlock (&c->lock);
  if (r < GP_OK)
    say_code (problem, r);
  return r >= GP_OK;
}

int32_t
photos_camera_wait (uint64_t handle, int32_t timeout_ms, const char *dest_dir, uint64_t saved, uint64_t problem)
{
  photos_camera *c = camera_of (handle);
  CameraEventType type;
  void *data = NULL;
  int found = 0;
  int r;

  pthread_mutex_lock (&c->lock);
  r = gp_camera_wait_for_event (c->camera, timeout_ms, &type, &data, c->context);
  if (r >= GP_OK && type == GP_EVENT_FILE_ADDED && data != NULL)
    {
      CameraFilePath *p = data;
      r = fetch (c, p->folder, p->name, dest_dir, saved);
      found = 1;
    }
  pthread_mutex_unlock (&c->lock);
  free (data);
  if (r < GP_OK)
    {
      say_code (problem, r);
      return -1;
    }
  return found;
}

int32_t
photos_camera_operations (uint64_t handle)
{
  photos_camera *c = camera_of (handle);
  CameraAbilities a;
  int r;

  pthread_mutex_lock (&c->lock);
  r = gp_camera_get_abilities (c->camera, &a);
  pthread_mutex_unlock (&c->lock);
  return r < GP_OK ? 0 : (int32_t) a.operations;
}

int32_t
photos_camera_preview (uint64_t handle, uint64_t out, uint64_t problem)
{
  photos_camera *c = camera_of (handle);
  CameraFile *file = NULL;
  const char *bytes = NULL;
  unsigned long size = 0;
  int r;

  if ((r = gp_file_new (&file)) < GP_OK)
    {
      say_code (problem, r);
      return 0;
    }
  pthread_mutex_lock (&c->lock);
  r = gp_camera_capture_preview (c->camera, file, c->context);
  pthread_mutex_unlock (&c->lock);
  if (r >= GP_OK)
    r = gp_file_get_data_and_size (file, &bytes, &size);
  if (r >= GP_OK && size > 0)
    sinty_octets_append (out, (const uint8_t *) bytes, size);
  gp_file_unref (file);
  if (r < GP_OK)
    say_code (problem, r);
  return r >= GP_OK;
}

static void
walk (photos_camera *c, const char *folder, uint64_t out, int depth)
{
  CameraList *list = NULL;
  int i, n;

  if (depth > 8 || gp_list_new (&list) < GP_OK)
    return;
  if (gp_camera_folder_list_files (c->camera, folder, list, c->context) >= GP_OK)
    {
      n = gp_list_count (list);
      for (i = 0; i < n; i++)
        {
          const char *name = NULL;
          char *path;

          gp_list_get_name (list, i, &name);
          path = name != NULL ? joined (folder, name) : NULL;
          if (path == NULL)
            continue;
          sinty_octets_append (out, (const uint8_t *) path, strlen (path));
          sinty_octets_append (out, (const uint8_t *) "\n", 1);
          free (path);
        }
    }
  gp_list_reset (list);
  if (gp_camera_folder_list_folders (c->camera, folder, list, c->context) >= GP_OK)
    {
      n = gp_list_count (list);
      for (i = 0; i < n; i++)
        {
          const char *name = NULL;
          char *path;

          gp_list_get_name (list, i, &name);
          path = name != NULL ? joined (folder, name) : NULL;
          if (path == NULL)
            continue;
          walk (c, path, out, depth + 1);
          free (path);
        }
    }
  gp_list_free (list);
}

void
photos_camera_files (uint64_t handle, uint64_t out)
{
  photos_camera *c = camera_of (handle);

  pthread_mutex_lock (&c->lock);
  walk (c, "/", out, 0);
  pthread_mutex_unlock (&c->lock);
}

int32_t
photos_camera_download (uint64_t handle, const char *camera_path, const char *dest_dir, uint64_t saved, uint64_t problem)
{
  photos_camera *c = camera_of (handle);
  char *folder = strdup (camera_path);
  char *slash = strrchr (folder, '/');
  const char *name = slash != NULL ? slash + 1 : folder;
  int r;

  if (slash != NULL)
    *slash = '\0';
  pthread_mutex_lock (&c->lock);
  r = fetch (c, slash == NULL ? "." : folder[0] == '\0' ? "/" : folder, name, dest_dir, saved);
  pthread_mutex_unlock (&c->lock);
  free (folder);
  if (r < GP_OK)
    say_code (problem, r);
  return r >= GP_OK;
}
