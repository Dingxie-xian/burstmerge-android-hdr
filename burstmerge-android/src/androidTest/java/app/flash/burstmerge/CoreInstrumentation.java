package app.flash.burstmerge;

import android.app.Activity;
import android.app.Instrumentation;
import android.os.Bundle;
import android.util.Log;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;

public final class CoreInstrumentation extends Instrumentation {
    @Override public void onCreate(Bundle arguments) {
        super.onCreate(arguments);
        start();
    }

    @Override public void onStart() {
        Bundle report = new Bundle();
        try {
            checkInterface();
            checkMergedBracket();
            report.putString("stream", "\nStandalone RAW HDR AAR interface passed.\n");
            finish(Activity.RESULT_OK, report);
        } catch (Throwable failure) {
            report.putString("stream", "\n" + Log.getStackTraceString(failure) + "\n");
            finish(Activity.RESULT_CANCELED, report);
        }
    }

    private static void checkInterface() {
        float[] black = {64, 70, 81, 92};
        ByteBuffer shortRaw = ByteBuffer.allocateDirect(88).order(ByteOrder.LITTLE_ENDIAN);
        ByteBuffer longRaw = ByteBuffer.allocateDirect(79).order(ByteOrder.LITTLE_ENDIAN);
        for (int y = 0; y < 3; ++y) {
            for (int x = 0; x < 5; ++x) {
                shortRaw.putShort(5 + y * 22 + x * 4, (short) (51 + 17 * (y * 5 + x)));
                longRaw.putShort(7 + y * 18 + x * 3, (short) 1023);
            }
        }
        shortRaw.position(5).limit(67);
        longRaw.position(7).limit(57);
        RawHdr.Frame first = new RawHdr.Frame(longRaw, 18, 3, black, 1023, 12_000_000, 800, null);
        RawHdr.Frame second = new RawHdr.Frame(shortRaw, 22, 4, black, 1023, 6_000_000, 800, null);
        RawHdr.Result result = RawHdr.merge(first, second, 5, 3, 1, 0, RawHdr.Cfa.BGGR, 4, true);
        try (result; RawHdr.Result reversed = RawHdr.merge(second, first, 5, 3, 1, 0, RawHdr.Cfa.BGGR, 1, true)) {
            require(result.cropCfa == RawHdr.Cfa.GBRG && result.exposureTimeNs == 6_000_000 && result.iso == 800);
            require(result.diagnostics.referenceIndex() == 1 && reversed.diagnostics.referenceIndex() == 0);
            require(result.diagnostics.status() == RawHdr.Status.INSUFFICIENT_DETAIL &&
                    result.diagnostics.stageMillis(RawHdr.Stage.WARP) == 0 && result.diagnostics.saturatedFirst() == 15);
            require(shortRaw.position() == 5 && shortRaw.limit() == 67);
            shortRaw.putShort(5, (short) 1023);
            FloatBuffer output = FloatBuffer.allocate(16);
            output.position(1);
            result.copyRowsTo(output, 0, 3);
            FloatBuffer other = FloatBuffer.allocate(15);
            reversed.copyRowsTo(other, 0, 3);
            require(output.position() == 16);
            for (int i = 0; i < 15; ++i) {
                float level = black[2 * ((i / 5) % 2) + (i % 5) % 2];
                require(Math.abs(output.get(i + 1) - (51 + 17 * i - level) / (1023 - level)) < 1e-6f);
                require(output.get(i + 1) == other.get(i));
            }
            shortRaw.limit(66);
            try (RawHdr.Result invalid = RawHdr.merge(first, second, 5, 3, 1, 0, RawHdr.Cfa.BGGR, 4, true)) {
                throw new AssertionError("The RAW window ended before the final pixel.");
            } catch (IllegalArgumentException expected) {
                // The JNI layer must reject a one-byte truncation.
            }
        }
        result.close();
        try {
            result.copyRowsTo(FloatBuffer.allocate(5), 0, 1);
            throw new AssertionError("A closed Bayer result remained readable.");
        } catch (IllegalStateException expected) {
            // Reads take the same result lock as close().
        }
    }

    private static void require(boolean condition) {
        if (!condition) throw new AssertionError("Unexpected RAW HDR interface result.");
    }

    private static void checkMergedBracket() {
        int width = 384;
        int height = 320;
        int stride = width * 2 + 12;
        float[] black = {48, 64, 72, 82};
        ByteBuffer[] planes = {
            ByteBuffer.allocateDirect(stride * height).order(ByteOrder.LITTLE_ENDIAN),
            ByteBuffer.allocateDirect(stride * height).order(ByteOrder.LITTLE_ENDIAN),
        };
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                int hash = (x / 2 * 483047) ^ (y / 2 * 934987);
                int site = 2 * (y & 1) + (x & 1);
                float light = 0.075f + 0.10f * ((hash ^ (hash >>> 7)) & 255) / 255f + 0.02f * site;
                if (x >= 222 && x < 278 && y >= 180 && y < 236) light = 0.79f;
                for (int f = 0; f < planes.length; ++f) {
                    int dn = Math.min(1023, Math.round(black[site] + light * (2 - f) * (1023 - black[site])));
                    planes[f].putShort(y * stride + x * 2, (short) dn);
                }
            }
        }
        RawHdr.Frame first = new RawHdr.Frame(planes[0], stride, 2, black, 1023, 12_000_000, 800, null);
        RawHdr.Frame second = new RawHdr.Frame(planes[1], stride, 2, black, 1023, 6_000_000, 800, null);
        try (RawHdr.Result hdr = RawHdr.merge(first, second, width, height, 0, 0, RawHdr.Cfa.RGGB, 4, true)) {
            require(hdr.diagnostics.status() == RawHdr.Status.MERGED &&
                    hdr.diagnostics.shiftX() == 0 && hdr.diagnostics.shiftY() == 0 &&
                    hdr.diagnostics.reliableTiles() > 0 && hdr.diagnostics.contributingCells() > 0);
            require(hdr.diagnostics.clippedCells() > 0 && hdr.diagnostics.saturatedFirst() > 0);
            require(hdr.diagnostics.stageMillis(RawHdr.Stage.WARP) > 0 &&
                    hdr.diagnostics.stageMillis(RawHdr.Stage.SPATIAL) > 0);
            FloatBuffer row = FloatBuffer.allocate(width);
            hdr.copyRowsTo(row, 200, 1);
            require(Math.abs(row.get(250) - 0.79f) < 0.002f);
        }
    }
}
