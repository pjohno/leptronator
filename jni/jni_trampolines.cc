/*
 * Copyright (C) 2023 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 * Modified by The Leptronator contributors for Android 14 (API 34); see the Git history for the changes.
 */

#include "berberis/jni/jni_trampolines.h"

#include <sys/mman.h>

#include <cstdint>
#include <cstring>
#include <deque>
#include <map>
#include <mutex>
#include <vector>

#include <jni.h>  // NOLINT [build/include_order]

#include "berberis/base/checks.h"
#include "berberis/base/logging.h"
#include "berberis/guest_os_primitives/guest_map_shadow.h"
#include "berberis/base/gettid.h"
#include "berberis/base/tracing.h"
#include "berberis/guest_abi/function_wrappers.h"
#include "berberis/guest_abi/guest_arguments.h"
#include "berberis/guest_abi/guest_params.h"
#include "berberis/guest_abi/guest_type.h"
#include "berberis/guest_os_primitives/guest_thread.h"
#include "berberis/guest_state/guest_addr.h"
#include "berberis/guest_state/guest_state.h"
#include "berberis/native_bridge/jmethod_shorty.h"
#include "berberis/runtime_primitives/host_code.h"
#include "berberis/runtime_primitives/known_guest_function_wrapper.h"
#include "berberis/runtime_primitives/runtime_library.h"

#include "guest_jni_trampolines.h"

// #define LOG_JNI(...) TRACE_AND_ALOGE(__VA_ARGS__)
#define LOG_JNI(...)

namespace berberis {

namespace {

char ConvertDalvikTypeCharToWrapperTypeChar(char c) {
  switch (c) {
    case 'V':  // void
      return 'v';
    case 'Z':  // boolean
      return 'z';
    case 'B':  // byte
      return 'b';
    case 'S':  // short
      return 's';
    case 'C':  // char
      return 'c';
    case 'I':  // int
      return 'i';
    case 'L':  // class object - pointer
      return 'p';
    case 'J':  // long
      return 'l';
    case 'F':  // float
      return 'f';
    case 'D':  // double
      return 'd';
    default:
      FATAL("Failed to convert Dalvik char '%c'", c);
  }
}

void ConvertDalvikShortyToWrapperSignature(char* dst,
                                           int size,
                                           const char* src,
                                           bool add_jnienv_and_jobject) {
  // return type, env and clazz.
  CHECK_GT(size, 3);
  char* cur = dst;
  *cur++ = ConvertDalvikTypeCharToWrapperTypeChar(*src++);

  if (add_jnienv_and_jobject) {
    *cur++ = 'p';
    *cur++ = 'p';
  }

  while (*src) {
    CHECK_LT(cur, dst + (size - 1));
    *cur++ = ConvertDalvikTypeCharToWrapperTypeChar(*src++);
  }

  *cur = '\0';
}

void RunGuestJNIFunction(GuestAddr pc, GuestArgumentBuffer* buf) {
  auto [host_jni_env] = HostArgumentsValues<void(JNIEnv*)>(buf);
  {
    auto&& [guest_jni_env] = GuestArgumentsReferences<void(JNIEnv*)>(buf);
    guest_jni_env = ToGuestJNIEnv(host_jni_env);
  }
  RunGuestCall(pc, buf);
}

void RunGuestJNIOnLoad(GuestAddr pc, GuestArgumentBuffer* buf) {
  auto [host_java_vm, reserved] = HostArgumentsValues<decltype(JNI_OnLoad)>(buf);
  {
    auto&& [guest_java_vm, reserved] = GuestArgumentsReferences<decltype(JNI_OnLoad)>(buf);
    guest_java_vm = ToGuestJavaVM(host_java_vm);
  }
  RunGuestCall(pc, buf);
}

}  // namespace

HostCode WrapGuestJNIFunction(GuestAddr pc,
                              const char* shorty,
                              const char* name,
                              bool has_jnienv_and_jobject) {
  const size_t size = strlen(shorty);
  char signature[size + /* env, clazz and trailing zero */ 3];
  ConvertDalvikShortyToWrapperSignature(
      signature, sizeof(signature), shorty, has_jnienv_and_jobject);
  auto guest_runner = has_jnienv_and_jobject ? RunGuestJNIFunction : RunGuestCall;
  return WrapGuestFunctionImpl(pc, signature, guest_runner, name);
}

// region leptronator
bool ConvertDalvikSignatureToShorty(const char* signature, char* shorty, size_t size) {
  if (signature == nullptr || shorty == nullptr || size < 2) {
    return false;
  }
  const char* src = signature;
  if (*src == '!') {
    ++src;
  }
  if (*src++ != '(') {
    return false;
  }
  // Parses one type at *pos into a shorty character; returns false if malformed.
  auto parse_type = [](const char*& pos, char* out) {
    char c = *pos;
    if (c == '[') {
      while (*pos == '[') {
        ++pos;
      }
      if (*pos == 'L') {
        while (*pos != '\0' && *pos != ';') {
          ++pos;
        }
        if (*pos != ';') return false;
      } else if (*pos == '\0' || strchr("ZBCSIJFD", *pos) == nullptr) {
        return false;
      }
      ++pos;
      *out = 'L';
      return true;
    }
    if (c == 'L') {
      while (*pos != '\0' && *pos != ';') {
        ++pos;
      }
      if (*pos != ';') return false;
      ++pos;
      *out = 'L';
      return true;
    }
    if (c != '\0' && strchr("ZBCSIJFDV", c) != nullptr) {
      ++pos;
      *out = c;
      return true;
    }
    return false;
  };
  size_t n = 1;  // shorty[0] is the return type, filled in last
  while (*src != ')') {
    if (*src == '\0' || n + 1 >= size) {
      return false;
    }
    if (!parse_type(src, &shorty[n]) || shorty[n] == 'V') {
      return false;  // void is not a parameter type
    }
    ++n;
  }
  ++src;  // ')'
  if (!parse_type(src, &shorty[0]) || *src != '\0') {
    return false;
  }
  shorty[n] = '\0';
  return true;
}

JNINativeMethod* ConvertGuestJNINativeMethods(const JNINativeMethod* methods, int count) {
  JNINativeMethod* host_methods = new JNINativeMethod[count > 0 ? count : 1];
  for (int i = 0; i < count; ++i) {
    host_methods[i] = methods[i];
    GuestAddr pc = ToGuestAddr(methods[i].fnPtr);
    if (methods[i].fnPtr == nullptr || !GuestMapShadow::GetInstance()->IsExecutable(pc, 1)) {
      continue;  // host code (or nullptr): ART calls it directly
    }
    constexpr size_t kMaxShortySize = 256;
    char shorty[kMaxShortySize];
    if (!ConvertDalvikSignatureToShorty(methods[i].signature, shorty, kMaxShortySize)) {
      // Leave it to ART, which rejects malformed signatures before any call.
      ALOGE("RegisterNatives: cannot parse signature \"%s\" of %s; not wrapping",
            methods[i].signature ? methods[i].signature : "(null)",
            methods[i].name ? methods[i].name : "(null)");
      continue;
    }
    // @CriticalNative methods take no JNIEnv*/jclass; ART only allows those
    // with RegisterNatives for boot-image classes, so app methods always do.
    host_methods[i].fnPtr = const_cast<void*>(WrapGuestJNIFunction(
        pc, shorty, methods[i].name ? methods[i].name : "(registered)", true));
  }
  return host_methods;
}
// endregion

HostCode WrapGuestJNIOnLoad(GuestAddr pc) {
  return WrapGuestFunctionImpl(pc, "ipp", RunGuestJNIOnLoad, "JNI_OnLoad");
}

namespace {

std::vector<jvalue> ConvertVAList(JNIEnv* env, jmethodID methodID, GuestVAListParams&& params) {
  std::vector<jvalue> result;
  const char* short_signature = GetJMethodShorty(env, methodID);
  CHECK(short_signature);
  short_signature++;  // skip return value
  int len = strlen(short_signature);
  result.resize(len);
  for (int i = 0; i < len; i++) {
    jvalue& arg = result[i];
    char c = short_signature[i];
    switch (c) {
      case 'Z':  // boolean (u8)
        arg.z = params.GetParam<uint8_t>();
        break;
      case 'B':  // byte (i8)
        arg.b = params.GetParam<int8_t>();
        break;
      case 'S':  // short (i16)
        arg.s = params.GetParam<int16_t>();
        break;
      case 'C':  // char (u16)
        arg.c = params.GetParam<uint16_t>();
        break;
      case 'I':  // int (i32)
        arg.i = params.GetParam<int32_t>();
        break;
      case 'J':  // long (i64)
        arg.j = params.GetParam<int64_t>();
        break;
      case 'F':  // float - passed as double
        arg.f = params.GetParam<double>();
        break;
      case 'D':  // double
        arg.d = params.GetParam<double>();
        break;
      case 'L':  // class object (pointer)
        arg.l = params.GetParam<jobject>();
        break;
      default:
        FATAL("Failed to convert Dalvik char '%c'", c);
        break;
    }
  }
  return result;
}

// jint RegisterNatives(
//     JNIEnv *env, jclass clazz,
//     const JNINativeMethod *methods, jint nMethods);
void DoTrampoline_JNIEnv_RegisterNatives(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JNIEnv>().functions->RegisterNatives);
  auto [guest_env, arg_clazz, arg_methods, arg_n] = GuestParamsValues<PFN_callee>(state);
  JNIEnv* arg_env = ToHostJNIEnv(guest_env);

  // Leptronator (Android 14): wrap guest fnPtrs; see ConvertGuestJNINativeMethods.
  JNINativeMethod* host_methods = ConvertGuestJNINativeMethods(arg_methods, arg_n);
  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
  ret = (arg_env->functions)->RegisterNatives(arg_env, arg_clazz, host_methods, arg_n);
  delete[] host_methods;
}

// jint GetJavaVM(
//     JNIEnv *env, JavaVM **vm);
void DoTrampoline_JNIEnv_GetJavaVM(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JNIEnv>().functions->GetJavaVM);
  auto [guest_env, arg_vm] = GuestParamsValues<PFN_callee>(state);
  JNIEnv* arg_env = ToHostJNIEnv(guest_env);
  JavaVM* host_vm;

  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
  ret = (arg_env->functions)->GetJavaVM(arg_env, &host_vm);
  if (ret == 0) {
    *bit_cast<GuestType<JavaVM*>*>(arg_vm) = ToGuestJavaVM(host_vm);
  }
}

void DoTrampoline_JNIEnv_CallStaticVoidMethodV(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JNIEnv>().functions->CallStaticVoidMethodV);
  auto [arg_env, arg_1, arg_2, arg_va] = GuestParamsValues<PFN_callee>(state);
  JNIEnv* arg_0 = ToHostJNIEnv(arg_env);
  std::vector<jvalue> arg_vector = ConvertVAList(arg_0, arg_2, ToGuestAddr(arg_va));
  jvalue* arg_3 = &arg_vector[0];

  // Note, this call is the only difference from the auto-generated trampoline.
  JNIEnv_CallStaticVoidMethodV_ForGuest(arg_0, arg_1, arg_2, arg_3);

  (arg_0->functions)->CallStaticVoidMethodA(arg_0, arg_1, arg_2, arg_3);
}

// region digitalis
// jfieldID GetStaticFieldID(JNIEnv*, jclass, const char* name, const char* sig);
//
// A guest jclass is an opaque JNI reference passed through unchanged. Heavily
// obfuscated anti-tamper SDKs (Baidu Maps' sofire / libsofiresec) resolve a
// custom-loaded class via FindClass from a host-spawned worker thread whose
// managed class-loader context can't see that class, so FindClass returns null;
// the SDK then feeds that null straight into GetStaticFieldID. Under the
// emulator's host ART CheckJNI (enabled on userdebug builds; OFF on production
// devices) a null jclass is a process-fatal abort ("java_class == null in call
// to GetStaticFieldID"), which on Baidu Maps kills the :SandBoxProcess. Mirror
// the production (CheckJNI-off) path: on a null jclass, return a null jfieldID
// to the guest without entering host ART, so the abort can't fire and the SDK
// takes its own (null-tolerant) failure branch. arm64-guest only; the riscv64
// build reproduces the original auto-generated forwarding (byte-identical).
void DoTrampoline_JNIEnv_GetStaticFieldID(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JNIEnv>().functions->GetStaticFieldID);
  auto [guest_env, arg_clazz, arg_name, arg_sig] = GuestParamsValues<PFN_callee>(state);
  JNIEnv* arg_env = ToHostJNIEnv(guest_env);

  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
#if defined(NATIVE_BRIDGE_GUEST_ARCH_ARM64)
  if (arg_clazz == nullptr) {
    TRACE("GetStaticFieldID: guest passed null jclass; returning null jfieldID "
          "instead of aborting under host CheckJNI");
    ret = nullptr;
    return;
  }
#endif
  ret = (arg_env->functions)->GetStaticFieldID(arg_env, arg_clazz, arg_name, arg_sig);
}
// endregion

struct KnownMethodTrampoline {
  unsigned index;
  TrampolineFunc marshal_and_call;
};

#include "jni_trampolines-inl.h"  // NOLINT(build/include)

// According to our observations there is only one instance of JavaVM
// and there are 1 or sometimes more instances of JNIEnv per thread created
// by Java Runtime (JNIEnv instances are not shared between different threads).
//
// This is why we store one global mapping for JavaVM for the app.
// And multiple mappings of JNIEnv per thread. There is often only one JNIEnv
// per thread, but we have seen examples where 2 instances where created.
//
// It is likely that the new JNIEnv instance for the thread supersedes the
// previous one but the code below does not make this assumption.
struct JNIEnvMapping {
  std::deque<JNIEnv> guest_jni_envs;
  std::map<GuestType<JNIEnv*>, JNIEnv*> guest_to_host_jni_env;
  std::map<JNIEnv*, GuestType<JNIEnv*>> host_to_guest_jni_env;
};

std::mutex g_jni_guard_mutex;

JavaVM g_guest_java_vm;
JavaVM* g_host_java_vm;

// TODO(b/399909631): Add a callback from GuestThread::Destroy to remove entries
// from this map.
std::map<pid_t, JNIEnvMapping> g_jni_env_mappings;

void RemoveJNIEnvMappingForTid(pid_t tid) {
  std::lock_guard<std::mutex> lock(g_jni_guard_mutex);
  g_jni_env_mappings.erase(tid);
}

void DoJavaVMTrampoline_DestroyJavaVM(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JavaVM>().functions->DestroyJavaVM);
  auto [arg_vm] = GuestParamsValues<PFN_callee>(state);
  JavaVM* arg_java_vm = ToHostJavaVM(arg_vm);

  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
  ret = (arg_java_vm->functions)->DestroyJavaVM(arg_java_vm);
}

// jint AttachCurrentThread(JavaVM*, JNIEnv**, void*);
void DoJavaVMTrampoline_AttachCurrentThread(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JavaVM>().functions->AttachCurrentThread);
  auto [arg_vm, arg_env_ptr, arg_args] = GuestParamsValues<PFN_callee>(state);
  JavaVM* arg_java_vm = ToHostJavaVM(arg_vm);
  JNIEnv* env = nullptr;

  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
  ret = (arg_java_vm->functions)->AttachCurrentThread(arg_java_vm, &env, arg_args);

  GuestType<JNIEnv*> guest_jni_env = ToGuestJNIEnv(env);
  memcpy(arg_env_ptr, &guest_jni_env, sizeof(guest_jni_env));
}

// jint DetachCurrentThread(JavaVM*);
void DoJavaVMTrampoline_DetachCurrentThread(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JavaVM>().functions->DetachCurrentThread);
  auto [arg_vm] = GuestParamsValues<PFN_callee>(state);
  JavaVM* arg_java_vm = ToHostJavaVM(arg_vm);

  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
  ret = (arg_java_vm->functions)->DetachCurrentThread(arg_java_vm);
}

// jint GetEnv(JavaVM*, void**, jint);
void DoJavaVMTrampoline_GetEnv(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JavaVM>().functions->GetEnv);
  auto [arg_vm, arg_env_ptr, arg_version] = GuestParamsValues<PFN_callee>(state);
  JavaVM* arg_java_vm = ToHostJavaVM(arg_vm);

  LOG_JNI("JavaVM::GetEnv(%p, %p, %d)", arg_java_vm, arg_env_ptr, arg_version);

  void* env = nullptr;
  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
  ret = (arg_java_vm->functions)->GetEnv(arg_java_vm, &env, arg_version);

  GuestType<JNIEnv*> guest_jni_env = ToGuestJNIEnv(static_cast<JNIEnv*>(env));
  memcpy(arg_env_ptr, &guest_jni_env, sizeof(guest_jni_env));

  LOG_JNI("= jint(%d)", ret);
}

// jint AttachCurrentThreadAsDaemon(JavaVM* vm, void** penv, void* args);
void DoJavaVMTrampoline_AttachCurrentThreadAsDaemon(HostCode /* callee */, ProcessState* state) {
  using PFN_callee = decltype(std::declval<JavaVM>().functions->AttachCurrentThreadAsDaemon);
  auto [arg_vm, arg_env_ptr, arg_args] = GuestParamsValues<PFN_callee>(state);
  JavaVM* arg_java_vm = ToHostJavaVM(arg_vm);

  JNIEnv* env = nullptr;
  auto&& [ret] = GuestReturnReference<PFN_callee>(state);
  ret = (arg_java_vm->functions)->AttachCurrentThreadAsDaemon(arg_java_vm, &env, arg_args);

  GuestType<JNIEnv*> guest_jni_env = ToGuestJNIEnv(env);
  memcpy(arg_env_ptr, &guest_jni_env, sizeof(guest_jni_env));
}

void WrapJavaVM(void* java_vm) {
  HostCode* vtable = *reinterpret_cast<HostCode**>(java_vm);
  // vtable[0] is NULL
  // vtable[1] is NULL
  // vtable[2] is NULL

  WrapHostFunctionImpl(vtable[3], DoJavaVMTrampoline_DestroyJavaVM, "JavaVM::DestroyJavaVM");

  WrapHostFunctionImpl(
      vtable[4], DoJavaVMTrampoline_AttachCurrentThread, "JavaVM::AttachCurrentThread");

  WrapHostFunctionImpl(
      vtable[5], DoJavaVMTrampoline_DetachCurrentThread, "JavaVM::DetachCurrentThread");

  WrapHostFunctionImpl(vtable[6], DoJavaVMTrampoline_GetEnv, "JavaVM::GetEnv");

  WrapHostFunctionImpl(vtable[7],
                       DoJavaVMTrampoline_AttachCurrentThreadAsDaemon,
                       "JavaVM::AttachCurrentThreadAsDaemon");
}

// We set this to 1 when host JavaVM functions are wrapped.
std::atomic<uint32_t> g_java_vm_wrapped = {0};

// region digitalis
// Wrap each distinct host JNIEnv function table exactly once, keyed by the
// JNINativeInterface* the env points at. A single process-global "wrapped once"
// flag is insufficient for a guest that hosts more than one Java runtime /
// function table: Chromium's sandboxed renderer is forked from its own
// app-zygote and runs with a FRESH host JNIEnv whose table was never registered
// as guest trampolines, and an inherited global flag then suppresses wrapping.
// The renderer's first JNI call (NewStringUTF) then branches straight into host
// libart and trips berberis_HandleNoExec (SIGSEGV). Observed with Brave's
// sandboxed renderer. WrapJNIEnv (-> MakeTrampolineCallable) is idempotent per
// host function address, so wrapping additional tables only registers new
// addresses.
std::mutex g_jni_wrap_mutex;

// A JNIEnv is little more than a pointer to its JNINativeInterface dispatch
// table, so copying the JNIEnv struct for the guest left the guest pointing at
// the host runtime's own live table. Host code in the same process dispatches
// through that same table -- libhwui's SkJavaOutputStream::write reaches
// CallVoidMethodV that way -- so a guest that installs a JNI hook, by writing a
// GUEST function pointer over a table entry, redirects host callers into guest
// code. The host then fetches guest instructions from a page it cannot execute
// and takes SIGSEGV with pc == si_addr and si_code == SEGV_ACCERR. Seen with
// Kuaishou's libweapon anti-tamper SDK hooking a single entry: host callers of
// it died outright, and a host-created thread that entered the hook was left
// parked where ART could not suspend it, which ART ends with a "SuspendAll
// timeout" abort.
//
// So hand the guest its own copy of the table. The copy holds the same host
// function addresses, which is what WrapJNIEnv registers as guest-callable
// trampolines, so guest calls behave exactly as before; a guest-installed hook
// now lands in the guest's copy, where its pointers are callable, and the
// host's table keeps the host's own entries. One copy per host table, shared by
// every guest env pointing at that table, so a guest hook applies across guest
// threads as it would on a real device.
//
// Copy a dispatch table onto pages of its own, then make them read-only.
//
// Both properties matter for a guest that hooks the table. A hooking SDK calls
// mprotect() to open the table for writing and then restores the protection it
// found, exactly as it would on a real device where the runtime's table sits in
// read-only data. Had the copy lived in the heap, that restore would turn a
// page of unrelated allocations read-only and the next write to any of them
// would fault; and leaving the copy writable would mislead the SDK into
// restoring PROT_READ over a page that was never read-only to begin with. So
// the copy gets its own mapping, with the protection the host's table has.
//
// Never unmapped: a dispatch table lives as long as the runtime that owns it,
// and guest envs pointing at this copy outlive any scope here.
const JNINativeInterface* CopyJNIEnvTableToOwnPages(const JNINativeInterface* table) {
  void* pages = mmap(nullptr,
                     sizeof(JNINativeInterface),
                     PROT_READ | PROT_WRITE,
                     MAP_PRIVATE | MAP_ANONYMOUS,
                     -1,
                     0);
  if (pages == MAP_FAILED) {
    // Nothing useful to fall back to: handing back the host's own table is the
    // very aliasing this copy exists to prevent.
    LOG_ALWAYS_FATAL("Failed to allocate a guest copy of the JNIEnv dispatch table");
  }
  memcpy(pages, table, sizeof(JNINativeInterface));
  if (mprotect(pages, sizeof(JNINativeInterface), PROT_READ) != 0) {
    // Writable is still correct for dispatch; it only means a hooking guest
    // sees a protection the host's table would not have had.
    TRACE("Could not make the guest JNIEnv dispatch table read-only");
  }
  return static_cast<const JNINativeInterface*>(pages);
}

// Returns the table the guest env should use.
const JNINativeInterface* WrapJNIEnvTableOnce(JNIEnv* host_jni_env) {
  if (host_jni_env == nullptr) {
    return nullptr;
  }
  static auto* g_wrapped_jni_tables =
      new std::map<const JNINativeInterface*, const JNINativeInterface*>();
  const JNINativeInterface* table = host_jni_env->functions;
  std::lock_guard<std::mutex> lock(g_jni_wrap_mutex);
  auto [it, inserted] = g_wrapped_jni_tables->emplace(table, nullptr);
  if (inserted) {
    WrapJNIEnv(host_jni_env);
    it->second = CopyJNIEnvTableToOwnPages(table);
  }
  return it->second;
}
// endregion

}  // namespace

GuestType<JNIEnv*> ToGuestJNIEnv(JNIEnv* host_jni_env) {
  if (!host_jni_env) {
    return 0;
  }
  // region digitalis
  // Wrap this host env's JNINativeInterface table the first time we see it, and
  // take the guest-private copy of it to point the guest env at. Per-table (not
  // a single process-global flag) so a second Java runtime's fresh table — e.g.
  // Chromium's forked sandboxed renderer — is wrapped too.
  const JNINativeInterface* guest_table = WrapJNIEnvTableOnce(host_jni_env);
  // endregion

  std::lock_guard<std::mutex> lock(g_jni_guard_mutex);
  pid_t thread_id = GettidSyscall();
  JNIEnvMapping& mapping = g_jni_env_mappings[thread_id];

  auto it = mapping.host_to_guest_jni_env.find(host_jni_env);
  if (it != mapping.host_to_guest_jni_env.end()) {
    // region digitalis
    // ART swaps a thread's table in place to turn CheckJNI on or off and on
    // runtime shutdown, so a cached guest env can be pointing at the copy of a
    // table the host no longer uses. Re-point it at the current table's copy.
    JNIEnv* cached_guest_jni_env = ToHostAddr(it->second);
    if (cached_guest_jni_env->functions != guest_table) {
      cached_guest_jni_env->functions = guest_table;
    }
    // endregion
    return it->second;
  }

  mapping.guest_jni_envs.emplace_back(*host_jni_env);
  JNIEnv* guest_jni_env = &mapping.guest_jni_envs.back();
  // region digitalis
  guest_jni_env->functions = guest_table;
  // endregion
  auto [unused_it1, host_to_guest_inserted] =
      mapping.host_to_guest_jni_env.try_emplace(host_jni_env, guest_jni_env);
  CHECK(host_to_guest_inserted);

  auto [unused_it2, guest_to_host_inserted] =
      mapping.guest_to_host_jni_env.try_emplace(guest_jni_env, host_jni_env);
  CHECK(guest_to_host_inserted);

  return guest_jni_env;
}

JNIEnv* ToHostJNIEnv(GuestType<JNIEnv*> guest_jni_env) {
  std::lock_guard<std::mutex> lock(g_jni_guard_mutex);
  pid_t thread_id = GettidSyscall();
  JNIEnvMapping& mapping = g_jni_env_mappings[thread_id];

  auto it = mapping.guest_to_host_jni_env.find(guest_jni_env);

  if (it == mapping.guest_to_host_jni_env.end()) {
    TRACE_AND_ALOGE(
        "Unexpected guest JNIEnv: %p (it was never passed to guest), passing to host 'as is'",
        ToHostAddr(guest_jni_env));
    return ToHostAddr(guest_jni_env);
  }

  return it->second;
}

// region digitalis
#if defined(NATIVE_BRIDGE_GUEST_ARCH_ARM64) && defined(__ANDROID__)
// On a real device an app's own native code is implicitly exempt from non-SDK
// (hidden) API restrictions. Under NativeBridge the guest app's native code is
// translated guest code, which host ART classifies in a domain the app's
// exemptions don't cover, so a JNI lookup of a hidden method from guest native
// code is blocked. Gecko (Firefox) hits exactly this: AndroidBridge::GetMethodID
// for android.os.MessageQueue.next() returns null and MOZ_CRASH()es the process.
// Grant the process a blanket hidden-API exemption via host ART's VMRuntime as
// soon as we have the host JavaVM, mirroring real-device behaviour. Best-effort:
// any failure is traced and ignored. Called once, under g_jni_guard_mutex.
void GrantHiddenApiExemptions(JavaVM* host_java_vm) {
  JNIEnv* env = nullptr;
  if (host_java_vm->GetEnv(reinterpret_cast<void**>(&env), JNI_VERSION_1_6) != JNI_OK ||
      env == nullptr) {
    TRACE("GrantHiddenApiExemptions: no host JNIEnv, skipping");
    return;
  }
  // Clear any pending exception after EACH JNI lookup before making the next
  // JNI call. On a target-SDK-35 app whose calling context host ART attributes
  // to the app domain (e.g. bugsnag's NativeBridge on the stack), the
  // GetMethodID for the core-platform method setHiddenApiExemptions is denied
  // by hidden-API enforcement: it returns nullptr AND leaves a pending
  // NoSuchMethodError. Making any further JNI call (the FindClass below, or a
  // class resolution it triggers) while that exception is pending makes host
  // ART abort with "No pending exception expected". Clearing after every lookup
  // keeps this best-effort path able to bail cleanly instead of crashing the
  // process.
  jclass vmruntime_class = env->FindClass("dalvik/system/VMRuntime");
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
  }
  jclass string_class = env->FindClass("java/lang/String");
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
  }
  jmethodID get_runtime =
      vmruntime_class ? env->GetStaticMethodID(
                            vmruntime_class, "getRuntime", "()Ldalvik/system/VMRuntime;")
                      : nullptr;
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
  }
  jmethodID set_exemptions =
      vmruntime_class ? env->GetMethodID(
                            vmruntime_class, "setHiddenApiExemptions", "([Ljava/lang/String;)V")
                      : nullptr;
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
  }
  if (vmruntime_class == nullptr || get_runtime == nullptr || set_exemptions == nullptr ||
      string_class == nullptr) {
    TRACE("GrantHiddenApiExemptions: VMRuntime API not resolvable, skipping");
    return;
  }
  jobject runtime = env->CallStaticObjectMethod(vmruntime_class, get_runtime);
  // A single "L" entry matches the prefix of every signature, exempting all.
  jstring all = env->NewStringUTF("L");
  jobjectArray exemptions = env->NewObjectArray(1, string_class, all);
  if (runtime != nullptr && exemptions != nullptr) {
    env->CallVoidMethod(runtime, set_exemptions, exemptions);
  }
  if (env->ExceptionCheck()) {
    env->ExceptionClear();
    TRACE("GrantHiddenApiExemptions: setHiddenApiExemptions threw, ignoring");
  } else {
    TRACE("GrantHiddenApiExemptions: granted blanket hidden-API exemption");
  }
}
#endif
// endregion

GuestType<JavaVM*> ToGuestJavaVM(JavaVM* host_java_vm) {
  CHECK(host_java_vm);
  if (std::atomic_load_explicit(&g_java_vm_wrapped, std::memory_order_acquire) == 0U) {
    WrapJavaVM(host_java_vm);
    std::atomic_store_explicit(&g_java_vm_wrapped, 1U, std::memory_order_release);
  }

  std::lock_guard<std::mutex> lock(g_jni_guard_mutex);
  if (g_host_java_vm == nullptr) {
    g_guest_java_vm = *host_java_vm;
    g_host_java_vm = host_java_vm;
    // region digitalis
#if defined(NATIVE_BRIDGE_GUEST_ARCH_ARM64) && defined(__ANDROID__)
    GrantHiddenApiExemptions(host_java_vm);
#endif
    // endregion
  }

  if (g_host_java_vm != host_java_vm) {
    TRACE("Warning: Unexpected host JavaVM: %p (expecting %p), passing as is",
          host_java_vm,
          g_host_java_vm);
    return host_java_vm;
  }

  return &g_guest_java_vm;
}

JavaVM* ToHostJavaVM(GuestType<JavaVM*> guest_java_vm) {
  std::lock_guard<std::mutex> lock(g_jni_guard_mutex);
  if (ToHostAddr(guest_java_vm) == &g_guest_java_vm) {
    return g_host_java_vm;
  }

  TRACE("Warning: Unexpected guest JavaVM: %p (expecting %p), passing as is",
        ToHostAddr(guest_java_vm),
        &g_guest_java_vm);

  return ToHostAddr(guest_java_vm);
}

// region digitalis
JavaVM* GetHostJavaVM() {
  return g_host_java_vm;
}
// endregion

namespace {

GuestThreadExitListenerFn g_next_guest_thread_exit_listener = nullptr;

void JNIGuestThreadListener(pid_t tid) {
  RemoveJNIEnvMappingForTid(tid);
  if (g_next_guest_thread_exit_listener != nullptr) {
    g_next_guest_thread_exit_listener(tid);
  }
}

}  // namespace

void InitializeJNI() {
  RegisterKnownGuestFunctionWrapper("JNI_OnLoad", WrapGuestJNIOnLoad);
  CHECK(g_next_guest_thread_exit_listener == nullptr);
  g_next_guest_thread_exit_listener = RegisterGuestThreadExitListener(JNIGuestThreadListener);
}

}  // namespace berberis
