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

#ifndef BERBERIS_ANDROID_API_JNI_JNI_TRAMPOLINES_H_
#define BERBERIS_ANDROID_API_JNI_JNI_TRAMPOLINES_H_

#include <jni.h>

#include "berberis/guest_abi/guest_type.h"
#include "berberis/guest_state/guest_addr.h"
#include "berberis/runtime_primitives/host_code.h"

namespace berberis {

HostCode WrapGuestJNIFunction(GuestAddr pc,
                              const char* shorty,
                              const char* name,
                              bool has_jnienv_and_jobject);

// region leptronator
// Android 14's ART does not translate guest function pointers registered with
// RegisterNatives (NativeBridge getTrampolineForFunctionPointer is only used by
// later releases), so the guest-facing RegisterNatives paths convert them, as
// Android 14's Berberis did. Returns a new[]-allocated copy of `methods` in
// which every fnPtr that is executable guest code is replaced by a host
// trampoline; other pointers (host code, nullptr) are kept. A later ART that
// performs its own conversion sees host trampolines and leaves them alone.
JNINativeMethod* ConvertGuestJNINativeMethods(const JNINativeMethod* methods, int count);

// Converts a JNI method signature such as "(ILjava/lang/String;[J)V" (an
// optional leading '!' marks a legacy fast native) into a shorty ("VILL").
// Returns false for malformed signatures or when `size` is too small.
bool ConvertDalvikSignatureToShorty(const char* signature, char* shorty, size_t size);
// endregion

GuestType<JNIEnv*> ToGuestJNIEnv(JNIEnv* host_jni_env);
JNIEnv* ToHostJNIEnv(GuestType<JNIEnv*> guest_jni_env);

GuestType<JavaVM*> ToGuestJavaVM(JavaVM* host_java_vm);
JavaVM* ToHostJavaVM(GuestType<JavaVM*> guest_java_vm);

// region digitalis
// The host (x86_64) ART JavaVM captured at JNI_OnLoad, or nullptr if not yet
// captured. Lets a proxy trampoline obtain a valid host JNIEnv for the current
// thread (via GetEnv / AttachCurrentThread) when it must call a host JNI
// function but the guest-side JNIEnv it was handed is not a mapped host env
// (e.g. a guest-spawned worker thread never attached to the host VM).
JavaVM* GetHostJavaVM();
// endregion

void InitializeJNI();

}  // namespace berberis

#endif  // BERBERIS_ANDROID_API_JNI_JNI_TRAMPOLINES_H_
