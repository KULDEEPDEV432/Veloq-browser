// Copyright 2026 The Veloq Authors
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "chrome/browser/veloq/features/veloq_ocr_win.h"

#include <utility>

#include "base/containers/span.h"
#include "base/functional/bind.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/thread_pool.h"
#include "base/timer/elapsed_timer.h"
#include "ui/base/clipboard/clipboard_buffer.h"
#include "ui/base/clipboard/scoped_clipboard_writer.h"

#if BUILDFLAG(IS_WIN)
#include <roapi.h>
#include <robuffer.h>
#include <windows.graphics.imaging.h>
#include <windows.h>
#include <windows.media.ocr.h>
#include <windows.storage.streams.h>
#include <winstring.h>
#include <wrl/client.h>
#include <wrl/event.h>
#include <wrl/wrappers/corewrappers.h>

#include "base/synchronization/waitable_event.h"
#include "base/win/scoped_winrt_initializer.h"

using Microsoft::WRL::Callback;
using Microsoft::WRL::ComPtr;
using Microsoft::WRL::Wrappers::HStringReference;
#endif

namespace veloq {

namespace {

#if BUILDFLAG(IS_WIN)

mojom::OcrResultPtr MakeErrorResult(const std::string& message,
                                    int64_t duration_ms) {
  auto res = mojom::OcrResult::New();
  res->text = message;
  res->language = "unknown";
  res->duration_ms = duration_ms;
  res->success = false;
  return res;
}

// Background COM MTA execution function
mojom::OcrResultPtr ExecuteWinRtOcrBackground(const SkBitmap& bitmap) {
  base::ElapsedTimer timer;

  // Initialize Windows Runtime in MTA mode for this ThreadPool thread
  base::win::ScopedWinrtInitializer winrt_init;
  if (!winrt_init.Succeeded()) {
    return MakeErrorResult("Failed to initialize Windows Runtime (WinRT MTA)",
                           timer.Elapsed().InMilliseconds());
  }

  int width = bitmap.width();
  int height = bitmap.height();
  if (width <= 0 || height <= 0 || !bitmap.getPixels()) {
    return MakeErrorResult("Invalid input bitmap dimensions or empty pixels",
                           timer.Elapsed().InMilliseconds());
  }

  // 1. Obtain OcrEngine statics
  ComPtr<ABI::Windows::Media::Ocr::IOcrEngineStatics> ocr_statics;
  HStringReference ocr_class_name(RuntimeClass_Windows_Media_Ocr_OcrEngine);
  HRESULT hr = ::RoGetActivationFactory(ocr_class_name.Get(),
                                       IID_PPV_ARGS(&ocr_statics));
  if (FAILED(hr) || !ocr_statics) {
    return MakeErrorResult(
        "Windows.Media.Ocr.OcrEngine activation factory not available",
        timer.Elapsed().InMilliseconds());
  }

  // 2. Instantiate OcrEngine for user profile languages
  ComPtr<ABI::Windows::Media::Ocr::IOcrEngine> ocr_engine;
  hr = ocr_statics->TryCreateFromUserProfileLanguages(&ocr_engine);
  if (FAILED(hr) || !ocr_engine) {
    return MakeErrorResult(
        "No WinRT OCR engine installed or supported for user profile languages",
        timer.Elapsed().InMilliseconds());
  }

  // 3. Create WinRT SoftwareBitmap factory
  ComPtr<ABI::Windows::Graphics::Imaging::ISoftwareBitmapFactory> bitmap_factory;
  HStringReference bmp_class_name(
      RuntimeClass_Windows_Graphics_Imaging_SoftwareBitmap);
  hr = ::RoGetActivationFactory(bmp_class_name.Get(),
                               IID_PPV_ARGS(&bitmap_factory));
  if (FAILED(hr) || !bitmap_factory) {
    return MakeErrorResult("ISoftwareBitmapFactory activation failed",
                           timer.Elapsed().InMilliseconds());
  }

  // 4. Create destination SoftwareBitmap (Bgra8, Premultiplied)
  ComPtr<ABI::Windows::Graphics::Imaging::ISoftwareBitmap> software_bitmap;
  hr = bitmap_factory->CreateWithAlpha(
      ABI::Windows::Graphics::Imaging::BitmapPixelFormat_Bgra8, width, height,
      ABI::Windows::Graphics::Imaging::BitmapAlphaMode_Premultiplied,
      &software_bitmap);
  if (FAILED(hr) || !software_bitmap) {
    return MakeErrorResult("Failed to create SoftwareBitmap instance",
                           timer.Elapsed().InMilliseconds());
  }

  // 5. Create native IBuffer to copy SkBitmap BGRA pixels
  ComPtr<ABI::Windows::Storage::Streams::IBufferFactory> buffer_factory;
  HStringReference buf_class_name(
      RuntimeClass_Windows_Storage_Streams_Buffer);
  hr = ::RoGetActivationFactory(buf_class_name.Get(),
                               IID_PPV_ARGS(&buffer_factory));
  if (FAILED(hr) || !buffer_factory) {
    return MakeErrorResult("IBufferFactory activation failed",
                           timer.Elapsed().InMilliseconds());
  }

  uint32_t capacity = static_cast<uint32_t>(width * height * 4);
  ComPtr<ABI::Windows::Storage::Streams::IBuffer> buffer;
  hr = buffer_factory->Create(capacity, &buffer);
  if (FAILED(hr) || !buffer) {
    return MakeErrorResult("Failed to allocate WinRT IBuffer",
                           timer.Elapsed().InMilliseconds());
  }
  buffer->put_Length(capacity);

  ComPtr<Windows::Storage::Streams::IBufferByteAccess> byte_access;
  hr = buffer.As(&byte_access);
  if (FAILED(hr) || !byte_access) {
    return MakeErrorResult("Failed to query IBufferByteAccess",
                           timer.Elapsed().InMilliseconds());
  }

  byte* dst_bytes = nullptr;
  hr = byte_access->Buffer(&dst_bytes);
  if (FAILED(hr) || !dst_bytes) {
    return MakeErrorResult("Failed to obtain buffer pointer from IBuffer",
                           timer.Elapsed().InMilliseconds());
  }

  const uint8_t* src_pixels =
      static_cast<const uint8_t*>(UNSAFE_BUFFERS(bitmap.getPixels()));
  size_t row_bytes = bitmap.rowBytes();
  size_t target_row_bytes = static_cast<size_t>(width * 4);

  // Use base::span for safe buffer copy
  auto dst_span = UNSAFE_BUFFERS(base::as_writable_bytes(
      base::span<byte>(dst_bytes, capacity)));
  auto src_span = UNSAFE_BUFFERS(base::as_bytes(
      base::span<const uint8_t>(src_pixels, height * row_bytes)));

  if (row_bytes == target_row_bytes) {
    dst_span.copy_from(src_span.first(capacity));
  } else {
    for (int y = 0; y < height; ++y) {
      auto src_row = src_span.subspan(y * row_bytes, target_row_bytes);
      auto dst_row = dst_span.subspan(y * target_row_bytes, target_row_bytes);
      dst_row.copy_from(src_row);
    }
  }

  hr = software_bitmap->CopyFromBuffer(buffer.Get());
  if (FAILED(hr)) {
    return MakeErrorResult("SoftwareBitmap->CopyFromBuffer failed",
                           timer.Elapsed().InMilliseconds());
  }

  // 6. Execute RecognizeAsync
  ComPtr<ABI::Windows::Foundation::IAsyncOperation<
      ABI::Windows::Media::Ocr::OcrResult*>>
      async_op;
  hr = ocr_engine->RecognizeAsync(software_bitmap.Get(), &async_op);
  if (FAILED(hr) || !async_op) {
    return MakeErrorResult("OcrEngine->RecognizeAsync failed to start",
                           timer.Elapsed().InMilliseconds());
  }

  base::WaitableEvent completed_event(
      base::WaitableEvent::ResetPolicy::MANUAL,
      base::WaitableEvent::InitialState::NOT_SIGNALED);

  using HandlerType = ABI::Windows::Foundation::IAsyncOperationCompletedHandler<
      ABI::Windows::Media::Ocr::OcrResult*>;

  auto handler = Callback<HandlerType>(
      [&completed_event](
          ABI::Windows::Foundation::IAsyncOperation<
              ABI::Windows::Media::Ocr::OcrResult*>* /*op*/,
          AsyncStatus /*status*/) -> HRESULT {
        completed_event.Signal();
        return S_OK;
      });

  hr = async_op->put_Completed(handler.Get());
  if (FAILED(hr)) {
    return MakeErrorResult("Failed to set IAsyncOperation put_Completed",
                           timer.Elapsed().InMilliseconds());
  }

  completed_event.Wait();

  ComPtr<ABI::Windows::Media::Ocr::IOcrResult> ocr_result;
  hr = async_op->GetResults(&ocr_result);
  if (FAILED(hr) || !ocr_result) {
    return MakeErrorResult("GetResults failed on OCR async operation",
                           timer.Elapsed().InMilliseconds());
  }

  // 7. Extract recognized text lines
  ComPtr<ABI::Windows::Foundation::Collections::IVectorView<
      ABI::Windows::Media::Ocr::OcrLine*>>
      lines;
  hr = ocr_result->get_Lines(&lines);
  if (FAILED(hr) || !lines) {
    return MakeErrorResult("Failed to extract Lines from IOcrResult",
                           timer.Elapsed().InMilliseconds());
  }

  unsigned int line_count = 0;
  lines->get_Size(&line_count);

  std::string recognized_text;
  for (unsigned int i = 0; i < line_count; ++i) {
    ComPtr<ABI::Windows::Media::Ocr::IOcrLine> line;
    if (SUCCEEDED(lines->GetAt(i, &line)) && line) {
      HSTRING line_hstr = nullptr;
      if (SUCCEEDED(line->get_Text(&line_hstr)) && line_hstr) {
        unsigned int len = 0;
        PCWSTR raw_buf = ::WindowsGetStringRawBuffer(line_hstr, &len);
        if (raw_buf && len > 0) {
          if (!recognized_text.empty()) {
            recognized_text += "\n";
          }
          recognized_text += base::WideToUTF8(std::wstring(raw_buf, len));
        }
        ::WindowsDeleteString(line_hstr);
      }
    }
  }

  auto result = mojom::OcrResult::New();
  result->text = recognized_text;
  result->language = "auto";
  result->duration_ms = timer.Elapsed().InMilliseconds();
  result->success = true;
  return result;
}

#endif  // BUILDFLAG(IS_WIN)

}  // namespace

VeloqOcrWin::VeloqOcrWin() = default;

VeloqOcrWin::~VeloqOcrWin() = default;

void VeloqOcrWin::RecognizeFromBitmap(const SkBitmap& bitmap,
                                     OcrCallback callback) {
#if BUILDFLAG(IS_WIN)
  // Create a deep copy of the SkBitmap for thread-safe background processing
  SkBitmap immutable_bitmap;
  if (!bitmap.isImmutable()) {
    immutable_bitmap.allocPixels(bitmap.info());
    if (!bitmap.readPixels(immutable_bitmap.pixmap())) {
      auto result = mojom::OcrResult::New();
      result->text = "Failed to create deep copy of bitmap for OCR";
      result->language = "unknown";
      result->duration_ms = 0;
      result->success = false;
      std::move(callback).Run(std::move(result));
      return;
    }
    immutable_bitmap.setImmutable();
  } else {
    immutable_bitmap = bitmap;
  }

  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE,
      {base::MayBlock(), base::TaskPriority::USER_BLOCKING,
       base::TaskShutdownBehavior::SKIP_ON_SHUTDOWN},
      base::BindOnce(&ExecuteWinRtOcrBackground, immutable_bitmap),
      base::BindOnce(&VeloqOcrWin::OnOcrCompleted, weak_factory_.GetWeakPtr(),
                     std::move(callback)));
#else
  auto result = mojom::OcrResult::New();
  result->text = "WinRT OCR is only supported on Windows platforms";
  result->language = "unknown";
  result->duration_ms = 0;
  result->success = false;
  std::move(callback).Run(std::move(result));
#endif
}

void VeloqOcrWin::RecognizeRegion(const SkBitmap& full_bitmap,
                                 const gfx::Rect& region,
                                 OcrCallback callback) {
  if (region.IsEmpty() || full_bitmap.empty()) {
    RecognizeFromBitmap(full_bitmap, std::move(callback));
    return;
  }

  SkIRect subset_rect = SkIRect::MakeXYWH(region.x(), region.y(),
                                          region.width(), region.height());
  SkBitmap cropped_bitmap;
  if (!full_bitmap.extractSubset(&cropped_bitmap, subset_rect)) {
    RecognizeFromBitmap(full_bitmap, std::move(callback));
    return;
  }

  RecognizeFromBitmap(cropped_bitmap, std::move(callback));
}

void VeloqOcrWin::OnOcrCompleted(OcrCallback callback,
                                mojom::OcrResultPtr result) {
  if (result->success && !result->text.empty()) {
    // Automatically copy extracted text to OS clipboard
    ui::ScopedClipboardWriter writer(ui::ClipboardBuffer::kCopyPaste);
    writer.WriteText(base::UTF8ToUTF16(result->text));
  }

  std::move(callback).Run(std::move(result));
}

}  // namespace veloq
