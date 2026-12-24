using System.Text;

namespace Ck2Net.Api
{
    /// <summary>The POST /game/screenshot status bytes (ck2net/gen/abi.csv word 168).</summary>
    internal static unsafe partial class Ck2NetRuntime
    {
        internal const int ScreenshotOutInts = 8;
        internal const int ScreenshotSubmitAccepted = 0;
        internal const int ScreenshotSubmitBusy = 1;
        internal const int ScreenshotSubmitInvalid = 2;
        internal const int ScreenshotSubmitPathRefused = 3;
        internal const int ScreenshotSubmitRendererUnavailable = 4;
        internal const int ScreenshotSubmitDeviceLost = 5;
        internal const int ScreenshotSubmitUserDirectoryUnavailable = 6;

        internal const int ScreenshotPollDone = 0;
        internal const int ScreenshotPollPending = 1;
        internal const int ScreenshotPollUnknownJob = 2;
        internal const int ScreenshotPollCaptureFailed = 3;
        internal const int ScreenshotPollWriteFailed = 4;
        internal const int ScreenshotPollPathRefused = 5;
        internal const int ScreenshotPollDeviceLost = 6;

        /// <summary>Calls ABI word CaptureScreenshot (168) op 0 submit on the game thread; fills values with the new job id in values[0] on accepted.</summary>
        internal static byte CaptureScreenshotStart(int mode, string pathUtf8, int[] values)
        {
            if (!_bound || _table.CaptureScreenshot == null || values == null ||
                values.Length < ScreenshotOutInts)
                return ScreenshotSubmitInvalid;
            for (int index = 0; index < values.Length; ++index)
                values[index] = 0;
            byte[] utf8 = Encoding.UTF8.GetBytes(pathUtf8 + "\0");
            fixed (byte* text = utf8)
            fixed (int* outValues = values)
                return _table.CaptureScreenshot(0, 0, mode, (nint)text, outValues);
        }

        /// <summary>Calls ABI word CaptureScreenshot (168) op 1 poll on the game thread; on 0 done values holds jobId, output width/height, source width/height, bytes, mode, 0.</summary>
        internal static byte CaptureScreenshotPoll(int jobId, int[] values)
        {
            if (!_bound || _table.CaptureScreenshot == null || values == null ||
                values.Length < ScreenshotOutInts)
                return ScreenshotPollUnknownJob;
            for (int index = 0; index < values.Length; ++index)
                values[index] = 0;
            fixed (int* outValues = values)
                return _table.CaptureScreenshot(1, jobId, 0, 0, outValues);
        }

        /// <summary>Calls ABI word CaptureScreenshot (168) op 2 cancel on the game thread: 0 cancelled, 1 not found, 2 already encoding or writing.</summary>
        internal static byte CaptureScreenshotCancel(int jobId)
        {
            if (!_bound || _table.CaptureScreenshot == null)
                return 1;
            return _table.CaptureScreenshot(2, jobId, 0, 0, null);
        }
    }
}
