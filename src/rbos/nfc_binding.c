#include <string.h>
#include "rbos/native.h"
#include "rbos/nfc.h"

static const struct rbos_backend *device;
static mrbc_class *nfc_class;
static const mrbc_tcb *owner;
static bool closing;

static uint8_t *ndef_buffer(void)
{
#if !defined(__ZEPHYR__) || defined(CONFIG_RBOS_NFC)
  static uint8_t ndef[RBOS_NFC_NDEF_MAX];
  return ndef;
#else
  return NULL;
#endif
}

static enum rbos_status stop(void)
{
  enum rbos_status status = device->nfc_stop(device->context);
  if (status == RBOS_OK) {
    owner = NULL;
    closing = false;
  }
  return status;
}

void rbos_nfc_service(void)
{
  if (!owner) return;
  if (owner->state == TASKSTATE_DORMANT) closing = true;
  if (closing) (void)stop();
}

static bool receiver(mrbc_vm *vm, mrbc_value *value)
{
  if (!rbos_require_type(vm, value, MRBC_TT_CLASS)) return false;
  if (value->cls == nfc_class) return true;
  mrbc_raise(vm, MRBC_CLASS(TypeError), "Expected NFC class");
  return false;
}

static bool supported(mrbc_vm *vm)
{
  return (ndef_buffer() && device && device->nfc_start && device->nfc_stop) ||
    rbos_require_status(vm, RBOS_UNSUPPORTED);
}

static bool valid_utf8(const uint8_t *s, unsigned size)
{
  for (unsigned i = 0; i < size;) {
    unsigned first = s[i++];
    if (first < 0x80) continue;
    if (first < 0xc2 || first > 0xf4) return false;
    unsigned tail = first < 0xe0 ? 1 : first < 0xf0 ? 2 : 3;
    if (tail > size - i) return false;
    unsigned min = first == 0xe0 ? 0xa0 : first == 0xf0 ? 0x90 : 0x80;
    unsigned max = first == 0xed ? 0x9f : first == 0xf4 ? 0x8f : 0xbf;
    if (s[i] < min || s[i] > max) return false;
    for (++i; --tail; ++i)
      if (s[i] < 0x80 || s[i] > 0xbf) return false;
  }
  return true;
}

static bool letter(uint8_t byte)
{
  return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

static bool digit(uint8_t byte)
{
  return byte >= '0' && byte <= '9';
}

static bool valid_uri(const uint8_t *s, unsigned size)
{
  if (!size || !letter(s[0])) return false;
  unsigned i = 1;
  for (; i < size && s[i] != ':'; ++i)
    if (!letter(s[i]) && !digit(s[i]) && s[i] != '+' && s[i] != '-' && s[i] != '.')
      return false;
  if (i == size) return false;
  for (++i; i < size; ++i)
    if (s[i] <= 0x20 || s[i] >= 0x7f) return false;
  return true;
}

static bool valid_lang(const uint8_t *s, unsigned size)
{
  if (!size || !letter(s[0])) return false;
  for (unsigned i = 1; i < size; ++i)
    if (!letter(s[i]) && !digit(s[i]) &&
        (s[i] != '-' || i + 1 == size || s[i - 1] == '-')) return false;
  return true;
}

static void start(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !receiver(vm, &v[0])) return;
  MRBC_KW_ARG(uri, text, lang);
  bool valid = MRBC_KW_END();
  bool uri_record = MRBC_KW_ISVALID(uri);
  bool has_text = MRBC_KW_ISVALID(text);
  bool has_lang = MRBC_KW_ISVALID(lang);
  if (valid && !(uri_record ? !has_text && !has_lang : has_text && has_lang)) {
    mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Specify uri or text and lang");
    valid = false;
  }
  mrbc_value *message = uri_record ? &uri : &text;
  if (valid) valid = rbos_require_type(vm, message, MRBC_TT_STRING) &&
    (uri_record || rbos_require_type(vm, &lang, MRBC_TT_STRING));
  if (valid) {
    unsigned size = mrbc_string_size(message);
    unsigned lang_size = uri_record ? 0 : mrbc_string_size(&lang);
    const uint8_t *data = (const uint8_t *)mrbc_string_cstr(message);
    const uint8_t *language = uri_record ? NULL : (const uint8_t *)mrbc_string_cstr(&lang);
    unsigned payload = 1 + lang_size + size;
    bool short_record = payload <= UINT8_MAX;
    unsigned header = short_record ? 4 : 7;
    if (lang_size > 63 || payload + header > RBOS_NFC_NDEF_MAX) {
      mrbc_raise(vm, MRBC_CLASS(RangeError), "NDEF record is too large");
    } else if (uri_record ? !valid_uri(data, size) :
               !valid_lang(language, lang_size) || !size || !valid_utf8(data, size)) {
      mrbc_raise(vm, MRBC_CLASS(ArgumentError), "Invalid NFC record contents");
    } else if (supported(vm)) {
      rbos_nfc_service();
      if (owner) {
        rbos_require_status(vm, RBOS_BUSY);
      } else {
        uint8_t *ndef = ndef_buffer();
        ndef[0] = short_record ? 0xd1 : 0xc1;
        ndef[1] = 1;
        if (!short_record) {
          ndef[2] = ndef[3] = 0;
          ndef[4] = payload >> 8;
        }
        ndef[header - 2] = payload;
        ndef[header - 1] = uri_record ? 'U' : 'T';
        ndef[header] = lang_size;
        if (lang_size) memcpy(ndef + header + 1, language, lang_size);
        memcpy(ndef + header + 1 + lang_size, data, size);
        if (rbos_require_status(vm, device->nfc_start(device->context, ndef, header + payload))) {
          owner = mrbc_get_tcb(vm);
          MRBC_KW_DELETE(uri, text, lang);
          SET_NIL_RETURN();
          return;
        }
      }
    }
  }
  MRBC_KW_DELETE(uri, text, lang);
}

static void nfc_stop(mrbc_vm *vm, mrbc_value v[], int argc)
{
  if (!rbos_require_argc(vm, argc, 0, 0) || !MRBC_KW_END() ||
      !receiver(vm, &v[0]) || !supported(vm)) return;
  rbos_nfc_service();
  if (owner && (owner != mrbc_get_tcb(vm) || closing)) {
    rbos_require_status(vm, RBOS_BUSY);
    return;
  }
  if (!owner || rbos_require_status(vm, stop())) SET_NIL_RETURN();
}

static void nfc_new(mrbc_vm *vm, mrbc_value v[], int argc)
{
  mrbc_raise(vm, MRBC_CLASS(TypeError), "NFC cannot be instantiated");
}

void rbos_nfc_define(const struct rbos_backend *backend)
{
  device = backend;
  nfc_class = mrbc_define_class(NULL, "NFC", NULL);
  mrbc_define_method(NULL, nfc_class, "new", nfc_new);
  mrbc_define_method(NULL, nfc_class, "start", start);
  mrbc_define_method(NULL, nfc_class, "stop", nfc_stop);
}
