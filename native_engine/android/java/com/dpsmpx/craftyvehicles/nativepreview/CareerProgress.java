package com.dpsmpx.craftyvehicles.nativepreview;

// Derived from existing local success totals. No stored unlock flags,
// paid advantages or authoritative network privileges.
final class CareerProgress {
    private CareerProgress(){}
    // Stable keys preserve the original three lesson preference flags.
    enum Lesson {
        DRIVE("drive","Drive and park","Drive through the first goal, then park in the second. Use DRIVE, LEFT/RIGHT and BRAKE."),
        REVERSE("reverse","Reverse and return","Reverse through the two rear markers, stop in the far bay, then drive back and park at the start."),
        STEERING("steering","Steer around obstacles","Drive around alternating barriers through the left and right markers, then park at the end."),
        CARGO("cargo","Attach and deliver cargo","Reverse toward the crate. Use Equipment to attach the winch, tow it to the goal, then stop and release."),
        TARGET("target","Target practice","Select group 1 in Game actions, align with the center target and use Fire pulse.");
        final String key,label,instructions;
        Lesson(String key,String label,String instructions){this.key=key;this.label=label;this.instructions=instructions;}
        static Lesson byKey(String key){for(Lesson l:values())if(l.key.equals(key))return l;return null;}
        static int completed(java.util.function.Predicate<String> read){
            int count=0;for(Lesson l:values())if(read.test(l.key))count++;return count;
        }
        static Lesson next(java.util.function.Predicate<String> read){
            for(Lesson l:values())if(!read.test(l.key))return l;return null;
        }
    }
    // Recognition only: derived from current local records, not an inventory or entitlement.
    enum Milestone {
        FIRST_CONTRACT("First contract",1),
        THREE_DISCIPLINES("Versatile engineer",3),
        FIVE_OFFICIAL_MAPS("Course explorer",5),
        THREE_GOLD_MAPS("Gold collector",3),
        ALL_LESSONS("Training graduate",Lesson.values().length),
        TEN_CONTRACTS("Experienced engineer",10);
        final String label;final int target;
        Milestone(String label,int target){this.label=label;this.target=target;}
    }
    static final class Milestones {
        private final long total;
        private final int disciplines,officialMaps,goldMaps,lessons;
        Milestones(java.util.function.ToLongFunction<String> read,java.util.List<String> index,int lessons){
            long completed=0;int branches=0,maps=0,golds=0;
            for(String category:new String[]{"ENGINEERING","FREIGHT","TRAINING","RACING","CONVOY","COMBINED"}){
                long n=Math.max(0,read.applyAsLong("objective_"+category+"_SUCCESS"));
                completed=CareerRecord.add(completed,n);if(n>0)branches++;
            }
            // Only unique non-custom map entries, never repeated wins on the same map.
            java.util.Set<String> seen=new java.util.HashSet<>();
            for(String entry:index){
                if(seen.size()>=CareerMapIndex.LIMIT)break;
                if(!CareerMapIndex.validEntry(entry)||!seen.add(entry)||CareerMapIndex.label(entry).equals("custom"))continue;
                String prefix=CareerMapIndex.prefix(entry);
                if(read.applyAsLong(prefix+"SUCCESS")>0){maps++;if(read.applyAsLong(prefix+"medal_3")>0)golds++;}
            }
            total=completed;disciplines=branches;officialMaps=maps;goldMaps=golds;this.lessons=Math.max(0,Math.min(Lesson.values().length,lessons));
        }
        int progress(Milestone m){
            long n;
            switch(m){
                case FIRST_CONTRACT:case TEN_CONTRACTS:n=total;break;
                case THREE_DISCIPLINES:n=disciplines;break;
                case FIVE_OFFICIAL_MAPS:n=officialMaps;break;
                case THREE_GOLD_MAPS:n=goldMaps;break;
                default:n=lessons;
            }
            return (int)Math.min(m.target,n);
        }
        int earned(){int n=0;for(Milestone m:Milestone.values())if(progress(m)==m.target)n++;return n;}
    }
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
    // A best time is absent until a positive, successful result is recorded.
    // Old aggregate totals cannot reconstruct personal bests.
    static long bestTime(long current,long ticks,boolean success){
        current=Math.max(0,current);
        if(!success||ticks<=0)return current;
        return current==0?ticks:Math.min(current,ticks);
    }
    static long bestScore(long current,long score,boolean success){
        return success?Math.max(Math.max(0,current),Math.max(0,score)):Math.max(0,current);
    }
    static int bestMedal(long gold,long silver,long bronze){
        return gold>0?3:silver>0?2:bronze>0?1:0;
    }
    static String time(long ticks){
        if(ticks<=0)return "—";
        long seconds=ticks/120;
        long hundredths=(ticks%120)*100/120;
        return seconds+"."+(hundredths<10?"0":"")+hundredths+" s";
    }
    static long attempts(long wins,long losses,long draws){
        return CareerRecord.add(CareerRecord.add(wins,losses),draws);
    }
    static String progress(long completed){
        int level=level(completed);
        if(level==3)return "Max rank | Challenge available";
        long next=level==2?10:level==1?3:1;
        return Math.max(0,completed)+"/"+next+" to next rank | "+(challengeUnlocked(completed)?"Challenge available":"Challenge unlock: 3");
    }
}
