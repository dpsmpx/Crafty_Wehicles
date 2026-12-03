package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

final class SelectionInspector {
    static final int POSITION=1,BEAM_PROFILE=2,LOGIC=4,TUNING=8,FLEX_PROFILE=16;
    static final class Logic {
        final int id,a,b,out;final double threshold;
        Logic(int id,int a,int b,int out,double threshold){this.id=id;this.a=a;this.b=b;this.out=out;this.threshold=threshold;}
        static Logic parse(String raw){
            if(raw==null||raw.length()>256)return null;
            String[] p=raw.split("\\t",-1);if(p.length!=5)return null;
            try{
                int id=Integer.parseInt(p[0]);double a=Double.parseDouble(p[1]),b=Double.parseDouble(p[2]),out=Double.parseDouble(p[3]),t=Double.parseDouble(p[4]);
                if(id<1||id>100000000||!channel(a)||!channel(b)||!channel(out)||!validThreshold(t))return null;
                return new Logic(id,(int)a,(int)b,(int)out,t);
            }catch(NumberFormatException ex){return null;}
        }
        static boolean channel(double n){return Double.isFinite(n)&&n>=0&&n<=16&&Math.floor(n)==n;}
        static boolean validThreshold(double n){return Double.isFinite(n)&&n>=0&&n<=1;}
        String payload(int a,int b,int out,double t){
            if(!channel(a)||!channel(b)||!channel(out)||!validThreshold(t))throw new IllegalArgumentException("Invalid logic settings");
            return "["+id+","+this.a+","+this.b+","+this.out+","+threshold+","+a+","+b+","+out+","+t+"]";
        }
    }
    static final class LogicGraph {
        static final int INPUT_A=1,INPUT_B=2,OUTPUT=4,MANUAL=8,POSITION_BINDING=16;
        static final int UNCONFIGURED=17;
        static final class Node {
            final int id,roles,a,b,out;final String name;final boolean configured;final double threshold;
            Node(int id,String name,int roles,boolean configured,int a,int b,int out,double threshold){
                this.id=id;this.name=name;this.roles=roles;this.configured=configured;this.a=a;this.b=b;this.out=out;this.threshold=threshold;
            }
            boolean has(int role){return (roles&role)!=0;}
            boolean produces(int channel){return configured&&channel>0&&has(OUTPUT)&&out==channel;}
            boolean consumes(int channel){return configured&&channel>0&&(has(INPUT_A)&&a==channel||has(INPUT_B)&&b==channel);}
            boolean manual(int channel){return configured&&channel>0&&has(MANUAL)&&a==channel;}
            boolean binding(int channel){return configured&&channel>0&&has(POSITION_BINDING)&&a==channel;}
            boolean matches(int channel){return channel==0||channel==UNCONFIGURED&&!configured||produces(channel)||consumes(channel)||manual(channel)||binding(channel);}
        }
        final List<Node> nodes;
        LogicGraph(List<Node> nodes){this.nodes=Collections.unmodifiableList(new ArrayList<>(nodes));}
        static LogicGraph parse(String raw){
            if(raw==null||raw.length()>32768)return null;
            String[] lines=raw.split("\\n",-1);
            if(lines.length<1||lines.length>129||!"LOGIC GRAPH1".equals(lines[0]))return null;
            List<Node> nodes=new ArrayList<>();Set<Integer> ids=new HashSet<>();
            try{
                for(int i=1;i<lines.length;i++){
                    String[] p=lines[i].split("\\t",-1);if(p.length!=8||p[1].isEmpty()||p[1].length()>128)return null;
                    int id=Integer.parseInt(p[0]),roles=Integer.parseInt(p[2]),flag=Integer.parseInt(p[3]),a=Integer.parseInt(p[4]),b=Integer.parseInt(p[5]),out=Integer.parseInt(p[6]);
                    double threshold=Double.parseDouble(p[7]);
                    if(id<1||id>100000000||!ids.add(id)||roles<=0||(roles&~31)!=0||flag<0||flag>1||
                        !Logic.channel(a)||!Logic.channel(b)||!Logic.channel(out)||!Logic.validThreshold(threshold))return null;
                    if(flag==0&&(a!=0||b!=0||out!=0||threshold!=0.5))return null;
                    nodes.add(new Node(id,p[1],roles,flag==1,a,b,out,threshold));
                }
            }catch(NumberFormatException ex){return null;}
            return new LogicGraph(nodes);
        }
        List<Node> filter(int channel,String query,PartCatalog.Translate translate){
            List<Node> result=new ArrayList<>();
            String q=query==null?"":query.trim().toLowerCase(Locale.ROOT).replace('ё','е');
            for(Node n:nodes){
                String hay=(n.id+" "+n.name+" "+translate.label(n.name)).toLowerCase(Locale.ROOT).replace('ё','е');
                if(n.matches(channel)&&hay.contains(q))result.add(n);
            }
            return result;
        }
        // Counts refer to distinct components, not configured pin count.
        int[] counts(int channel){
            int[] n=new int[4];
            for(Node row:nodes){
                if(row.produces(channel))n[0]++;
                if(row.consumes(channel))n[1]++;
                if(row.manual(channel))n[2]++;
                if(row.binding(channel))n[3]++;
            }
            return n;
        }
        int configured(){int count=0;for(Node n:nodes)if(n.configured)count++;return count;}
    }
    static int[] tuningBounds(String kind,String key){
        switch(kind){
            case "wheel_config":
                switch(key){
                    case "spring":return new int[]{60,150};case "travel":return new int[]{75,125};
                    case "damping":return new int[]{70,150};case "grip":return new int[]{80,120};
                    case "steering":return new int[]{-100,150};case "drive":return new int[]{0,100};case "brake":return new int[]{0,150};
                }break;
            case "actuator_config":
                switch(key){
                    case "range":return new int[]{25,100};case "speed":case "force":return new int[]{50,150};
                    case "initial":return new int[]{0,100};
                }break;
            case "weapon_config":if(key.equals("group"))return new int[]{1,4};break;
        }
        return null;
    }
    static String[] tuningChoices(String kind,String key){
        if(!"transmission".equals(kind))return null;
        switch(key){
            case "mode":return new String[]{"direct","auto","manual"};
            case "profile":return new String[]{"road","crawl","sport"};
            case "steering_mode":return new String[]{"axle","differential"};
            case "tire_model":return new String[]{"force","rotational"};
            default:return null;
        }
    }
    static boolean tuningBoolean(String kind,String key){return kind.equals("actuator_config")&&key.equals("bipolar")||kind.equals("weapon_config")&&key.equals("powered");}
    static boolean tuningValue(String kind,String key,String value){
        String[] choices=tuningChoices(kind,key);
        if(choices!=null)return Arrays.asList(choices).contains(value);
        if(tuningBoolean(kind,key))return "true".equals(value)||"false".equals(value);
        int[] range=tuningBounds(kind,key);
        if(range==null)return false;
        try{double n=Double.parseDouble(value);return Double.isFinite(n)&&Math.floor(n)==n&&n>=range[0]&&n<=range[1];}
        catch(NumberFormatException ex){return false;}
    }
    static final String[] FLEX_FIELDS={"Free length (m)","Stiffness","Damping","Force limit (N)","Break force (N)"};
    static int flexKind(String name){
        return "Spring".equals(name)?0:"Rope".equals(name)?1:"Damper".equals(name)?2:-1;
    }
    static boolean validFlex(int kind,double[] a){
        if(kind<0||kind>2||a==null||a.length!=5)return false;
        double[] low={0.05,0,0,0.01,0.01},high={100,1e7,1e6,1e8,1e9};
        for(int i=0;i<5;i++)if(!Double.isFinite(a[i])||a[i]<low[i]||a[i]>high[i])return false;
        return a[3]<=a[4]&&(kind==0?a[1]>0:kind==1?a[1]==0&&a[2]==0:a[1]==0&&a[2]>0);
    }
    double[] flexValues(){
        if(kind!=Kind.FLEX)return null;
        double[] values=new double[5];
        try{for(int i=0;i<5;i++)values[i]=Double.parseDouble(properties.getOrDefault(FLEX_FIELDS[i],""));}
        catch(NumberFormatException ex){return null;}
        return validFlex(flexKind(name),values)?values:null;
    }
    int[] endpoints(){
        String[] parts=properties.getOrDefault("Endpoint nodes","").split(" / ",-1);
        if(parts.length!=2)return null;
        try{
            int a=Integer.parseInt(parts[0]),b=Integer.parseInt(parts[1]);
            return a>0&&a<=100000000&&b>0&&b<=100000000&&a!=b?new int[]{a,b}:null;
        }catch(NumberFormatException ex){return null;}
    }
    static String numbers(double[] values){
        StringBuilder out=new StringBuilder();for(double n:values){if(out.length()>0)out.append(',');out.append(Double.toString(n));}return out.toString();
    }
    String flexPayload(double[] next){
        double[] old=flexValues();int[] ends=endpoints();int type=flexKind(name);
        if(!has(FLEX_PROFILE)||old==null||ends==null||!validFlex(type,next))throw new IllegalArgumentException("Invalid link parameters");
        return "["+id+","+type+","+ends[0]+","+ends[1]+","+numbers(old)+","+numbers(next)+"]";
    }
    enum Kind {NONE,GROUP,PART,NODE,PORT,BEAM,FLEX}
    final Kind kind;
    final int id,count,caps;
    final String name;
    final Map<String,String> properties;
    private SelectionInspector(Kind kind,int id,int count,int caps,String name,Map<String,String> props){
        this.kind=kind;this.id=id;this.count=count;this.caps=caps;this.name=name;this.properties=Collections.unmodifiableMap(new LinkedHashMap<>(props));
    }
    boolean has(int cap){return (caps&cap)!=0;}
    static SelectionInspector parse(String text){
        if(text==null||text.length()>4096)return null;
        String[] rows=text.split("\n",-1);
        if(rows.length<2||rows.length>16||!"INSPECTOR1".equals(rows[0]))return null;
        String[] h=rows[1].split("\t",-1);
        if(h.length!=5||h[4].isEmpty()||h[4].length()>128)return null;
        try{
            Kind k=Kind.valueOf(h[0]);int id=Integer.parseInt(h[1]),count=Integer.parseInt(h[2]),caps=Integer.parseInt(h[3]);
            if(id<0||id>100000000||count<0||count>512||caps<0||(caps&~31)!=0)return null;
            int allowed=k==Kind.PART?POSITION|LOGIC|TUNING:k==Kind.NODE?POSITION:k==Kind.BEAM?BEAM_PROFILE:k==Kind.FLEX?FLEX_PROFILE:0;
            if((caps&~allowed)!=0)return null;
            if(k==Kind.NONE?(id!=0||count!=0):k==Kind.GROUP?(id!=0||count==0):(id==0||count!=1))return null;
            LinkedHashMap<String,String> props=new LinkedHashMap<>();
            for(int i=2;i<rows.length;i++){
                String[] row=rows[i].split("\t",-1);
                if(row.length!=2||row[0].isEmpty()||row[0].length()>64||row[1].length()>128||props.put(row[0],row[1])!=null)return null;
            }
            if(k==Kind.BEAM){
                int mat=Integer.parseInt(props.get("Material")),section=Integer.parseInt(props.get("Section"));
                if(mat<0||mat>2||section<0||section>2)return null;
            }
            SelectionInspector result=new SelectionInspector(k,id,count,caps,h[4],props);
            if(result.has(FLEX_PROFILE)&&(result.flexValues()==null||result.endpoints()==null))return null;
            return result;
        }catch(IllegalArgumentException ex){return null;}
    }
    static int dockWidth(int width,int height){
        if(width<720||height<180)return 0;
        int panel=Math.min(340,Math.min(width*40/100,width-400));
        return panel>=280?panel:0;
    }
}
