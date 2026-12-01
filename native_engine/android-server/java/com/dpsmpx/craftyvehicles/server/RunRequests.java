package com.dpsmpx.craftyvehicles.server;

// Main-thread owned request gate. Worker callbacks carry the captured run
// number. Invalidating a run also releases its request slot.
final class RunRequests {
    private long run=-1;
    private boolean history;
    void reset(long generation){run=generation;history=false;}
    boolean beginHistory(long generation){
        if(run!=generation||history)return false;
        history=true;return true;
    }
    boolean finishHistory(long generation){
        if(run!=generation||!history)return false;
        history=false;return true;
    }
}
