package app.flash.burstmerge;

import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.util.Objects;

/** Synchronous two-exposure CPU Bayer merge. Call from a worker thread. */
public final class RawHdr {
    static {
        System.loadLibrary("burstmerge_android");
    }

    public enum Cfa { RGGB, GRBG, GBRG, BGGR }

    public enum Status {
        MERGED, INSUFFICIENT_OVERLAP, INSUFFICIENT_DETAIL, LOW_CORRELATION,
        AMBIGUOUS_MATCH, INCOHERENT_FIELD, NO_CONSISTENT_PIXELS
    }

    public enum Stage { UNPACK, HIGHLIGHTS, ALIGNMENT, WARP, NOISE, SPATIAL, BAYER }

    /** Little-endian RAW16 with position at the first crop pixel. Row and pixel strides are in bytes. */
    public static final class Frame {
        private final ByteBuffer plane;
        private final int rowStride, pixelStride, whiteLevel, iso;
        private final long exposureTimeNs;
        private final float[] blackLevels, highlightRatios;
        private final double[] noiseProfile;

        public Frame(ByteBuffer plane, int rowStride, int pixelStride, float[] blackLevels,
                     int whiteLevel, long exposureTimeNs, int iso, double[] noiseProfile) {
            this(plane, rowStride, pixelStride, blackLevels, whiteLevel, exposureTimeNs, iso, noiseProfile, null);
        }

        /**
         * Black and noise values are at the crop origin. Noise contains shot/read pairs in row-major
         * CFA order and may be null. Optional R/G/B ratios guide Bayer highlight recovery.
         */
        public Frame(ByteBuffer plane, int rowStride, int pixelStride, float[] blackLevels,
                     int whiteLevel, long exposureTimeNs, int iso, double[] noiseProfile, float[] highlightRatios) {
            this.plane = Objects.requireNonNull(plane);
            this.rowStride = rowStride;
            this.pixelStride = pixelStride;
            this.blackLevels = Objects.requireNonNull(blackLevels).clone();
            this.whiteLevel = whiteLevel;
            this.exposureTimeNs = exposureTimeNs;
            this.iso = iso;
            this.noiseProfile = noiseProfile == null ? null : noiseProfile.clone();
            this.highlightRatios = highlightRatios == null ? null : highlightRatios.clone();
        }
    }

    public static final class Diagnostics {
        private final double[] values;
        private Diagnostics(double[] values) { this.values = values; }

        public int referenceIndex() { return (int) values[0]; }
        public Status status() { return Status.values()[(int) values[1]]; }
        public int contributingCells() { return (int) values[2]; }
        public int clippedCells() { return (int) values[3]; }
        public int outsideCells() { return (int) values[4]; }
        public int shiftX() { return (int) values[5]; }
        public int shiftY() { return (int) values[6]; }
        public int texturedTiles() { return (int) values[7]; }
        public int reliableTiles() { return (int) values[8]; }
        public double globalOverlap() { return values[9]; }
        public double globalCorrelation() { return values[10]; }
        public double localOverlap() { return values[11]; }
        public double coherentNeighbors() { return values[12]; }
        public float minSample() { return (float) values[13]; }
        public float maxSample() { return (float) values[14]; }
        public int tileColumns() { return (int) values[15]; }
        public int tileRows() { return (int) values[16]; }
        public int saturatedFirst() { return (int) values[17]; }
        public int saturatedSecond() { return (int) values[18]; }
        public double stageMillis(Stage stage) { return values[19 + stage.ordinal()]; }
    }

    /** Owned, packed linear Float32 Bayer. Black=0, reference white=1. Signed headroom is retained. */
    public static final class Result implements AutoCloseable {
        public final int width, height, sensorX, sensorY, iso;
        public final Cfa cropCfa;
        public final long exposureTimeNs;
        public final Diagnostics diagnostics;
        private long handle;

        private Result(long handle, int width, int height, int sensorX, int sensorY, Cfa cfa,
                       Frame reference, Diagnostics diagnostics) {
            this.handle = handle;
            this.width = width;
            this.height = height;
            this.sensorX = sensorX;
            this.sensorY = sensorY;
            this.cropCfa = Cfa.values()[cfa.ordinal() ^ ((sensorX & 1) | ((sensorY & 1) << 1))];
            this.iso = reference.iso;
            this.exposureTimeNs = reference.exposureTimeNs;
            this.diagnostics = diagnostics;
        }

        public synchronized void copyRowsTo(FloatBuffer destination, int firstRow, int rowCount) {
            if (handle == 0) throw new IllegalStateException("The Bayer result is closed.");
            if (firstRow < 0 || firstRow > height || rowCount < 0 || rowCount > height - firstRow
                || destination.isReadOnly() || destination.remaining() < rowCount * width) {
                throw new IllegalArgumentException("Invalid Bayer row interval or destination.");
            }
            FloatBuffer source = nativeView(handle).order(ByteOrder.nativeOrder()).asFloatBuffer();
            source.position(firstRow * width);
            source.limit((firstRow + rowCount) * width);
            destination.put(source);
        }

        @Override public synchronized void close() {
            if (handle == 0) return;
            nativeClose(handle);
            handle = 0;
        }
    }

    private RawHdr() {}

    /**
     * Keeps the two inputs borrowed until return. Own the underlying camera images during the call.
     * The buffer positions and limits are read at the call. The output may outlive both inputs.
     */
    public static Result merge(Frame first, Frame second, int width, int height, int sensorX, int sensorY,
                               Cfa sensorCfa, int maxThreads, boolean recoverHighlights) {
        Objects.requireNonNull(first);
        Objects.requireNonNull(second);
        double[] values = new double[19 + Stage.values().length];
        long handle = nativeMerge(first, second, width, height, sensorX, sensorY, sensorCfa.ordinal(),
                                  maxThreads, recoverHighlights, values);
        if (handle == 0) throw new IllegalStateException("The native merge returned no Bayer image.");
        try {
            Diagnostics diagnostics = new Diagnostics(values);
            Frame reference = diagnostics.referenceIndex() == 0 ? first : second;
            return new Result(handle, width, height, sensorX, sensorY, sensorCfa, reference, diagnostics);
        } catch (RuntimeException | Error failure) {
            nativeClose(handle);
            throw failure;
        }
    }

    private static native long nativeMerge(Frame first, Frame second, int width, int height, int sensorX, int sensorY,
                                           int cfa, int maxThreads, boolean recoverHighlights, double[] report);
    private static native ByteBuffer nativeView(long handle);
    private static native void nativeClose(long handle);
}
