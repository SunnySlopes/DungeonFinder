package com.sunnyslopes.dungeonfinder;

public final class Smoke {
    public static void main(String[] args) {
        System.loadLibrary("dungeonjni");
        Dungeon[] all = DungeonBridge.search("12345", "1.21.1", -128, 128, -128, 128, 4, "all", "all");
        Dungeon[] zombies =
                DungeonBridge.search("12345", "1.21.1", -128, 128, -128, 128, 4, "zombie", "all");
        System.out.println("all=" + all.length + " zombies=" + zombies.length);
        for (Dungeon d : all) {
            System.out.println(d);
        }
        if (zombies.length > all.length) {
            throw new IllegalStateException("filter enlarged result");
        }
        for (Dungeon d : zombies) {
            if (!"zombie".equals(d.mob)) {
                throw new IllegalStateException("non-zombie in filter: " + d.mob);
            }
        }
    }
}