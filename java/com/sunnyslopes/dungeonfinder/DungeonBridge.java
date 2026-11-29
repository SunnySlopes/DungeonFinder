package com.sunnyslopes.dungeonfinder;

/**
 * JNI entry for dungeon-finder. Load with {@code System.loadLibrary("dungeonjni")}.
 */
public final class DungeonBridge {
    private DungeonBridge() {}

    /**
     * Search for confirmed spawners (monster rooms and/or mineshaft cave spiders).
     *
     * @param mobFilter    comma list skeleton,zombie,spider,cave_spider or "all" / null
     * @param layerFilter  comma list normal,deep or "all" / null (mineshaft ignores)
     * @param sourceFilter comma list dungeon,mineshaft or "all" / null
     * @param tileBlocks   horizontal tile size; &lt;=0 disables tiling
     */
    public static native Dungeon[] nativeSearch(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            String layerFilter,
            String sourceFilter,
            int tileBlocks);

    /**
     * Multi-link mode: AFK clusters with at least {@code minLinks} spawners in a 16-block sphere.
     * Layer is ignored. Mob/source filters still apply; sources mix when enabled.
     */
    public static native Cluster[] nativeSearchMulti(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            String sourceFilter,
            int minLinks,
            int tileBlocks);

    public static Dungeon[] search(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            String layerFilter) {
        return search(seed, version, minX, maxX, minZ, maxZ, threads, mobFilter, layerFilter, "all",
                2048);
    }

    public static Dungeon[] search(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            String layerFilter,
            int tileBlocks) {
        return search(seed, version, minX, maxX, minZ, maxZ, threads, mobFilter, layerFilter, "all",
                tileBlocks);
    }

    public static Dungeon[] search(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            String layerFilter,
            String sourceFilter,
            int tileBlocks) {
        return nativeSearch(
                seed,
                version,
                minX,
                maxX,
                minZ,
                maxZ,
                threads,
                mobFilter == null ? "all" : mobFilter,
                layerFilter == null ? "all" : layerFilter,
                sourceFilter == null ? "all" : sourceFilter,
                tileBlocks);
    }

    public static Cluster[] searchMulti(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            int minLinks) {
        return searchMulti(seed, version, minX, maxX, minZ, maxZ, threads, mobFilter, "all", minLinks,
                2048);
    }

    public static Cluster[] searchMulti(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            int minLinks,
            int tileBlocks) {
        return searchMulti(seed, version, minX, maxX, minZ, maxZ, threads, mobFilter, "all", minLinks,
                tileBlocks);
    }

    public static Cluster[] searchMulti(
            String seed,
            String version,
            int minX,
            int maxX,
            int minZ,
            int maxZ,
            int threads,
            String mobFilter,
            String sourceFilter,
            int minLinks,
            int tileBlocks) {
        return nativeSearchMulti(
                seed,
                version,
                minX,
                maxX,
                minZ,
                maxZ,
                threads,
                mobFilter == null ? "all" : mobFilter,
                sourceFilter == null ? "all" : sourceFilter,
                minLinks,
                tileBlocks);
    }
}
