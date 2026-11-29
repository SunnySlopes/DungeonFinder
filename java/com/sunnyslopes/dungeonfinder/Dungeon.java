package com.sunnyslopes.dungeonfinder;

/** One confirmed spawner (monster room or mineshaft cave spider). */
public final class Dungeon {
    public final int x;
    public final int y;
    public final int z;
    /** skeleton | zombie | spider | cave_spider */
    public final String mob;
    /** normal | deep (mineshaft uses normal) */
    public final String layer;
    /** dungeon | mineshaft */
    public final String source;
    public final int xr;
    public final int zr;

    public Dungeon(int x, int y, int z, String mob, String layer, String source, int xr, int zr) {
        this.x = x;
        this.y = y;
        this.z = z;
        this.mob = mob;
        this.layer = layer;
        this.source = source;
        this.xr = xr;
        this.zr = zr;
    }

    @Override
    public String toString() {
        return "Dungeon{x=" + x + ", y=" + y + ", z=" + z + ", mob=" + mob + ", layer=" + layer
                + ", source=" + source + "}";
    }
}
