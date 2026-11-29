package com.sunnyslopes.dungeonfinder;

/** Multi-mode AFK cluster: spawners all inside a 16-block sphere around afk. */
public final class Cluster {
    public final int afkX;
    public final int afkY;
    public final int afkZ;
    public final int links;
    public final double originDistance;
    public final Dungeon[] spawners;

    public Cluster(int afkX, int afkY, int afkZ, int links, double originDistance, Dungeon[] spawners) {
        this.afkX = afkX;
        this.afkY = afkY;
        this.afkZ = afkZ;
        this.links = links;
        this.originDistance = originDistance;
        this.spawners = spawners;
    }

    @Override
    public String toString() {
        return "Cluster{links=" + links + ", afk=(" + afkX + "," + afkY + "," + afkZ + "), origin="
                + originDistance + ", spawners=" + spawners.length + "}";
    }
}