package com.dpsmpx.craftyvehicles.nativepreview;

// Derived from existing local success totals. No stored unlock flags,
// paid advantages or authoritative network privileges.
final class CareerProgress {
    private CareerProgress(){}
    static int level(long completed){
        return completed>=10?3:completed>=3?2:completed>=1?1:0;
    }
    static String rank(long completed){
        switch(level(completed)){
            case 3:return "Expert";
            case 2:return "Specialist";
            case 1:return "Apprentice";
            default:return "Novice";
        }
    }
    static boolean challengeUnlocked(long completed){return completed>=3;}
    static String progress(long completed){
        int level=level(completed);
        if(level==3)return "Max rank | Challenge available";
        long next=level==2?10:level==1?3:1;
        return Math.max(0,completed)+"/"+next+" to next rank | "+(challengeUnlocked(completed)?"Challenge available":"Challenge unlock: 3");
    }
}
