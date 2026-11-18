package proglang;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Set;
import java.util.TreeSet;

/**
 * Run-scoped game state. No I/O.
 */
public final class GameState {
    public String playerName = "";
    public String pronounId = "";
    public int hearts = 3;
    public String room = "";
    public final List<String> inventory = new ArrayList<>();
    public final Set<String> flags = new TreeSet<>();
    public int turns = 0;
    public String approached = null;
    public final Set<String> taken = new HashSet<>();
    public final Set<String> defeated = new HashSet<>();
    public final Set<String> spared = new HashSet<>();
    public final Set<String> opened = new HashSet<>();
    public long startTimeNanos = System.nanoTime();
    public String lastDamageSource = null;
    public String outcome = null;
    public String endingId = null;

    public GameState() {}

    public GameState(String playerName, String pronounId, int hearts, String room) {
        this.playerName = playerName;
        this.pronounId = pronounId;
        this.hearts = hearts;
        this.room = room;
    }

    public boolean hasFlag(String flag) {
        return flags.contains(flag);
    }
}
