package com.sunnyslopes.dungeonfinder;

public final class SmokeMulti {
    public static void main(String[] args) {
        System.loadLibrary("dungeonjni");
        Cluster[] c = DungeonBridge.searchMulti("12345", "1.21.1", -512, 512, -512, 512, 4, "all", 2);
        System.out.println("clusters=" + c.length);
        if (c.length > 0) {
            System.out.println(c[0]);
        }
    }
}