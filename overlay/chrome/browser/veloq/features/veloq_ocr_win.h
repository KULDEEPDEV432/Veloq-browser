// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#ifndef CHROME_BROWSER_VELOQ_FEATURES_VELOQ_OCR_WIN_H_
#define CHROME_BROWSER_VELOQ_FEATURES_VELOQ_OCR_WIN_H_

#include <memory>
#include <string>

#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/task/task_traits.h"
#include "base/task/thread_pool.h"
#include "build/build_config.h"
#include "chrome/browser/veloq/features/veloq_features.mojom.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/gfx/geometry/rect.h"

namespace veloq {

class VeloqOcrWin {
 public:
  using OcrCallback = base::OnceCallback<void(mojom::OcrResultPtr)>;

  VeloqOcrWin();
  ~VeloqOcrWin();

  VeloqOcrWin(const VeloqOcrWin&) = delete;
  VeloqOcrWin& operator=(const VeloqOcrWin&) = delete;

  // Runs WinRT offline OCR asynchronously on the provided SkBitmap using a
  // background COM MTA task runner. Copies recognized text to the OS clipboard
  // upon completion and calls |callback| on the originating UI thread.
  void RecognizeFromBitmap(const SkBitmap& bitmap, OcrCallback callback);

  // Crops the SkBitmap to |region| and performs OCR.
  void RecognizeRegion(const SkBitmap& full_bitmap,
                       const gfx::Rect& region,
                       OcrCallback callback);

 private:
  void OnOcrCompleted(OcrCallback callback, mojom::OcrResultPtr result);

  base::WeakPtrFactory<VeloqOcrWin> weak_factory_{this};
};

}  // namespace veloq

#endif  // CHROME_BROWSER_VELOQ_FEATURES_VELOQ_OCR_WIN_H_
