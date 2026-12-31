package com.dpsmpx.craftyvehicles.nativepreview;

import java.util.*;

final class SelectionInspector {
    static final int POSITION=1,BEAM_PROFILE=2,LOGIC=4,TUNING=8,FLEX_PROFILE=16;
    // The existing ELEMENT LIST wire rows carry stable kind/ID pairs and
    // canonical English labels. Localized text is used only for presentation.
    static final class ElementList {
        static final String[] CATEGORIES={"All elements","Parts","Nodes and ports","Rigid connections","Flexible connections"};
        static final class Item {
            final int kind,id,x,y,z;final String name;
            Item(int kind,int id,String name,int x,int y,int z){this.kind=kind;this.id=id;this.name=name;this.x=x;this.y=y;this.z=z;}
            String key(){return kind+":"+id;}
            String payload(){return "["+kind+","+id+"]";}
            String label(java.util.function.Function<String,String> tr){
                return "#"+id+" "+tr.apply(name)+" ("+(kind>=2?tr.apply("Endpoint nodes")+": "+x+" / "+y:x+", "+y+", "+z)+")"+(kind==1?" · "+tr.apply("Quarter-grid units"):"");
            }
        }
        final List<Item> items;
        ElementList(List<Item> items){this.items=Collections.unmodifiableList(items);}
        static ElementList parse(String raw){
            if(raw==null||raw.length()>1048576)return null;
            List<Item> result=new ArrayList<>();Set<String> keys=new HashSet<>();
            if(raw.isEmpty())return new ElementList(result);
            String[] lines=raw.split("\\n",-1);
            if(lines.length>10000)return null;
            try{
                for(String line:lines){
                    String[] a=line.split("\\t",-1);
                    if(a.length!=6||a[2].isEmpty()||a[2].length()>128)return null;
                    int kind=Integer.parseInt(a[0]),id=Integer.parseInt(a[1]),x=Integer.parseInt(a[3]),y=Integer.parseInt(a[4]),z=Integer.parseInt(a[5]);
                    if(kind<0||kind>3||id<1||id>100000000||!keys.add(kind+":"+id))return null;
                    if(kind>=2&&(x<1||x>100000000||y<1||y>100000000||x==y||z!=0))return null;
                    result.add(new Item(kind,id,a[2],x,y,z));
                }
            }catch(NumberFormatException e){return null;}
            return new ElementList(result);
        }
        static String normalize(String s){return s.toLowerCase(Locale.ROOT).replace('ё','е');}
        List<Item> filter(int category,String query,java.util.function.Function<String,String> tr){
            if(category<0||category>=CATEGORIES.length)category=0;
            String q=normalize(query==null?"":query.trim());String[] terms=q.isEmpty()?new String[0]:q.split("\\s+");
            List<Item> result=new ArrayList<>();
            for(Item item:items){
                if(category!=0&&category!=item.kind+1)continue;
                String hay=normalize(item.label(tr)+" "+item.name+" "+CATEGORIES[item.kind+1]+" "+tr.apply(CATEGORIES[item.kind+1]));
                boolean match=true;
                for(String term:terms){
                    // A standalone #ID is an exact identity query.
                    if(term.startsWith("#")&&term.length()>1? !term.equals("#"+item.id):!hay.contains(term)){match=false;break;}
                }
                if(match)result.add(item);
            }
            return result;
        }
    }
    static final class Paint {
        static final String[] NAMES={"Factory color","Red paint","Blue paint","Green paint","Yellow paint","Orange paint","White paint","Graphite paint","Violet paint"};
        static final int[] COLORS={0xff657783,0xffc7332e,0xff2e6bd1,0xff3ba357,0xffdbb82e,0xffe06e2b,0xffd6d9d6,0xff3d424d,0xff8c54b8};
        final int common,count;final String token;
        Paint(int common,int count,String token){this.common=common;this.count=count;this.token=token;}
        static Paint parse(String raw){
            if(raw==null||raw.length()>262144)return null;
            String[] p=raw.split("\\t",-1);
            if(p.length!=3||!p[0].equals("PAINT UI1"))return null;
            try{
                int common=Integer.parseInt(p[1]);if(common< -1||common>8)return null;
                String[] rows=p[2].split(",",-1);if(rows.length>10000)return null;
                int prior=0,actual=-2;
                for(String row:rows){
                    if(!row.matches("[1-9][0-9]{0,8}:[0-8]"))return null;
                    String[] a=row.split(":");int id=Integer.parseInt(a[0]),color=Integer.parseInt(a[1]);
                    if(id<=prior||id>100000000)return null;prior=id;
                    if(actual==-2)actual=color;else if(actual!=color)actual=-1;
                }
                return actual==common?new Paint(common,rows.length,p[2]):null;
            }catch(NumberFormatException e){return null;}
        }
        String payload(int color){return color>=0&&color<NAMES.length?"["+color+",\""+token+"\"]":null;}
    }
    static final class ErasePreview {
        final int parts,nodes,beams,flex;final boolean cab;
        ErasePreview(int[] v){parts=v[0];nodes=v[1];beams=v[2];flex=v[3];cab=v[4]==1;}
        static ErasePreview parse(String raw){
            if(raw==null||raw.length()>128)return null;
            String[] p=raw.split("\\t",-1);
            if(p.length!=6||!"GROUP ERASE1".equals(p[0]))return null;
            int[] v=new int[5];
            try{for(int i=0;i<5;i++){v[i]=Integer.parseInt(p[i+1]);if(v[i]<0||v[i]>10000)return null;}}
            catch(NumberFormatException e){return null;}
            if(v[0]+v[1]+v[2]+v[3]==0||v[4]>1||v[4]==1&&v[0]==0)return null;
            return new ErasePreview(v);
        }
    }
    static final class GroupScope {
        final int selected,parts,nodes,beams,flex,boundaryBeams,boundaryFlex;
        final boolean cab;
        GroupScope(int[] v){selected=v[0];parts=v[1];nodes=v[2];beams=v[3];flex=v[4];boundaryBeams=v[5];boundaryFlex=v[6];cab=v[7]==1;}
        static GroupScope parse(String raw){
            if(raw==null||raw.length()>256)return null;
            String[] p=raw.split("\\t",-1);
            if(p.length!=9||!p[0].equals("GROUP SCOPE1"))return null;
            int[] v=new int[8];
            try{for(int i=0;i<8;i++){v[i]=Integer.parseInt(p[i+1]);if(v[i]<0||v[i]>10000)return null;}}
            catch(NumberFormatException e){return null;}
            if(v[0]==0||v[1]+v[2]==0||v[7]>1||v[7]==1&&v[1]==0)return null;
            return new GroupScope(v);
        }
        boolean canMove(){return boundaryBeams==0&&boundaryFlex==0;}
        boolean canCopy(){return !cab;}
    }
    static final class ElementGroup {
        final ElementList list;
        private final Set<String> selected=new LinkedHashSet<>();
        private ElementGroup(ElementList list){this.list=list;}
        static ElementGroup parse(String raw){
            if(raw==null||raw.length()>1310720||!raw.startsWith("ELEMENT GROUP1\n"))return null;
            int end=raw.indexOf('\n',15);if(end<0)return null;
            ElementList list=ElementList.parse(raw.substring(end+1));if(list==null)return null;
            ElementGroup group=new ElementGroup(list);
            Set<String> available=new HashSet<>();for(ElementList.Item item:list.items)available.add(item.key());
            String initial=raw.substring(15,end);
            if(!initial.isEmpty())for(String key:initial.split(",",-1))
                if(!available.contains(key)||!group.selected.add(key))return null;
            return group;
        }
        int count(){return selected.size();}
        boolean contains(ElementList.Item item){return selected.contains(item.key());}
        void toggle(ElementList.Item item){if(!selected.remove(item.key()))selected.add(item.key());}
        void setVisible(List<ElementList.Item> visible,boolean checked){
            for(ElementList.Item item:visible){if(checked)selected.add(item.key());else selected.remove(item.key());}
        }
        void clear(){selected.clear();}
        String payload(){
            StringBuilder out=new StringBuilder("[");boolean first=true;
            for(ElementList.Item item:list.items)if(contains(item)){
                if(!first)out.append(',');out.append(item.payload());first=false;
            }
            return out.append(']').toString();
        }
    }
    static final class MapObjects {
        static final int FIXED=1,MOVING=2,TARGET=4,LINKED=8,SELECTED=16;
        static final String[] NAMES={"Crate","Container","Plank","Platform","Barrel","Boulder"};
        static final class Item {
            final int id,kind,flags;final double[] values;
            Item(int id,int kind,int flags,double[] values){this.id=id;this.kind=kind;this.flags=flags;this.values=values;}
            boolean has(int flag){return (flags&flag)!=0;}
            boolean editable(int i){
                if(i<6)return !has(LINKED);
                if(i==6)return !has(FIXED)&&!has(MOVING);
                if(i<11)return has(MOVING);
                return has(TARGET);
            }
            boolean valid(double[] v){
                if(v==null||v.length!=13)return false;
                for(int i=0;i<v.length;i++){
                    if(!Double.isFinite(v[i])||!editable(i)&&v[i]!=values[i])return false;
                    if(i>=3&&i<=5&&v[i]!=values[i]&&(v[i]<0.05||v[i]>20))return false;
                }
                if(Math.abs(v[0])>1000||Math.abs(v[1])>100||Math.abs(v[2])>1000||v[6]<0.1||v[6]>100000)return false;
                if((kind==4||kind==5)&&Math.abs(v[3]-v[5])>1e-8)return false;
                if(has(MOVING)){
                    double distance=Math.hypot(Math.hypot(v[7],v[8]),v[9]);
                    if(v[10]<2||v[10]>120||distance<0.1||distance>30||distance*Math.PI/v[10]>2||
                        Math.abs(v[0]+v[7])>1000||Math.abs(v[1]+v[8])>100||Math.abs(v[2]+v[9])>1000)return false;
                }
                return !has(TARGET)||v[11]>=1&&v[11]<=1000&&v[12]>=1&&v[12]<=10000&&v[12]==Math.floor(v[12]);
            }
        }
        final String revision;final List<Item> items;
        MapObjects(String revision,List<Item> items){this.revision=revision;this.items=Collections.unmodifiableList(items);}
        static MapObjects parse(String raw){
            if(raw==null||raw.length()>65536)return null;
            String[] lines=raw.split("\\n",-1);
            if(lines.length<2||lines.length>130||!"MAP OBJECTS1".equals(lines[0])||!lines[1].matches("[0-9]{1,20}"))return null;
            List<Item> items=new ArrayList<>();Set<Integer> ids=new HashSet<>();
            try{
                for(int i=2;i<lines.length;i++){
                    String[] row=lines[i].split("\\t",-1);if(row.length!=16)return null;
                    int id=Integer.parseInt(row[0]),kind=Integer.parseInt(row[1]),flags=Integer.parseInt(row[2]);
                    if(id<1000||id>1000000||!ids.add(id)||kind<0||kind>5||flags<0||flags>31)return null;
                    double[] v=new double[13];for(int j=0;j<v.length;j++){v[j]=Double.parseDouble(row[j+3]);if(!Double.isFinite(v[j]))return null;}
                    Item item=new Item(id,kind,flags,v);
                    if(v[3]<=0||v[4]<=0||v[5]<=0||!item.valid(v)||
                       item.has(MOVING)&&(kind!=3||item.has(FIXED)||item.has(TARGET)||item.has(LINKED))||
                       !item.has(MOVING)&&(v[7]!=0||v[8]!=0||v[9]!=0||v[10]!=0)||
                       !item.has(TARGET)&&(v[11]!=0||v[12]!=0))return null;
                    items.add(item);
                }
            }catch(NumberFormatException ex){return null;}
            return new MapObjects(lines[1],items);
        }
        String payload(Item item,double[] values){
            if(!items.contains(item)||!item.valid(values))throw new IllegalArgumentException("Invalid map object settings");
            return "[\""+revision+"\","+item.id+","+numbers(values)+"]";
        }
        String payload(Item item,double[] values,double[] rotation){
            if(rotation==null||rotation.length!=3)throw new IllegalArgumentException("Invalid rotation");
            for(double angle:rotation)if(!Double.isFinite(angle)||Math.abs(angle)>180||item.has(LINKED)&&angle!=0)throw new IllegalArgumentException("Invalid rotation");
            String base=payload(item,values);
            return base.substring(0,base.length()-1)+","+numbers(rotation)+"]";
        }
        String selection(Item item){return "[\""+revision+"\","+item.id+"]";}
    }
    static final class MapLinks {
        static final String[] KINDS={"Spring","Rope","Damper"};
        static final class Body {
            final int id;final double[] center;
            Body(int id,double[] center){this.id=id;this.center=center;}
        }
        static final class Item {
            final int index,a,b,kind;final double[] anchors,profile;
            Item(int index,int a,int b,int kind,double[] anchors,double[] profile){this.index=index;this.a=a;this.b=b;this.kind=kind;this.anchors=anchors;this.profile=profile;}
        }
        final String revision;final List<Body> bodies;final List<Item> items;
        MapLinks(String revision,List<Body> bodies,List<Item> items){this.revision=revision;this.bodies=Collections.unmodifiableList(bodies);this.items=Collections.unmodifiableList(items);}
        static boolean coordinates(double[] v){
            if(v==null||v.length%3!=0)return false;
            for(int i=0;i<v.length;i++)if(!Double.isFinite(v[i])||Math.abs(v[i])>(i%3==1?100:1000))return false;
            return true;
        }
        Body body(int id){for(Body b:bodies)if(b.id==id)return b;return null;}
        static MapLinks parse(String raw){
            if(raw==null||raw.length()>65536)return null;
            String[] lines=raw.split("\\n",-1);
            if(lines.length<2||lines.length>178||!"MAP LINKS1".equals(lines[0])||!lines[1].matches("[0-9]{1,20}"))return null;
            List<Body> bodies=new ArrayList<>();List<Item> items=new ArrayList<>();Set<Integer> ids=new HashSet<>();
            try{
                for(int i=2;i<lines.length;i++){
                    String[] row=lines[i].split("\\t",-1);
                    if(row.length==5&&row[0].equals("B")){
                        int id=Integer.parseInt(row[1]);double[] p=new double[3];
                        for(int j=0;j<3;j++)p[j]=Double.parseDouble(row[j+2]);
                        if(id<1000||id>1000000||!ids.add(id)||!coordinates(p)||!items.isEmpty()||bodies.size()>=48)return null;
                        bodies.add(new Body(id,p));
                    }else if(row.length==15&&row[0].equals("L")){
                        int a=Integer.parseInt(row[1]),b=Integer.parseInt(row[2]),kind=Integer.parseInt(row[3]);
                        double[] p=new double[6],v=new double[5];
                        for(int j=0;j<6;j++)p[j]=Double.parseDouble(row[j+4]);
                        for(int j=0;j<5;j++)v[j]=Double.parseDouble(row[j+10]);
                        if(!ids.contains(a)||b!=0&&!ids.contains(b)||a==b||!coordinates(p)||!validFlex(kind,v)||items.size()>=128)return null;
                        items.add(new Item(items.size()+1,a,b,kind,p,v));
                    }else return null;
                }
            }catch(NumberFormatException e){return null;}
            return new MapLinks(lines[1],bodies,items);
        }
        String payload(int index,int a,int b,int kind,double[] anchors,double[] profile){
            if(index<0||index>items.size()||body(a)==null||b!=0&&body(b)==null||a==b||anchors==null||anchors.length!=6||!coordinates(anchors)||!validFlex(kind,profile))
                throw new IllegalArgumentException("Invalid map links");
            return "[\""+revision+"\","+index+","+a+","+b+","+kind+","+numbers(anchors)+","+numbers(profile)+"]";
        }
        String deletion(Item i){
            if(!items.contains(i))throw new IllegalArgumentException("Invalid map links");
            return "[\""+revision+"\","+i.index+"]";
        }
    }
    static final class MapBridges {
        static final int REFERENCED=1,SELECTED=2;
        static final class Item {
            final int id,flags;final double[] values;
            Item(int id,int flags,double[] values){this.id=id;this.flags=flags;this.values=values;}
            boolean has(int flag){return (flags&flag)!=0;}
            boolean editable(int i){return i>=9||!has(REFERENCED);}
            boolean valid(double[] v){
                if(v==null||v.length!=14)return false;
                for(int i=0;i<v.length;i++)if(!Double.isFinite(v[i])||!editable(i)&&v[i]!=values[i])return false;
                for(int i=0;i<6;i++)if(Math.abs(v[i])>(i%3==1?100:1000))return false;
                double span=Math.hypot(Math.hypot(v[3]-v[0],v[4]-v[1]),v[5]-v[2]);
                return span>=1&&span<=100&&Math.abs(v[4]-v[1])<=1e-8&&
                    v[6]>=2&&v[6]<=32&&v[6]==Math.floor(v[6])&&span/v[6]>=0.1&&span/v[6]<=40&&
                    id+v[6]<=1000001&&v[7]>=0.2&&v[7]<=10&&v[8]>=0.1&&v[8]<=2&&
                    v[9]>=0.1&&v[9]<=100000&&v[10]>0&&v[11]>=0&&v[11]<=10&&v[12]>=1&&v[12]<=1.5&&v[13]>0;
            }
        }
        final String revision;final List<Item> items;
        MapBridges(String revision,List<Item> items){this.revision=revision;this.items=Collections.unmodifiableList(items);}
        static MapBridges parse(String raw){
            if(raw==null||raw.length()>8192)return null;
            String[] lines=raw.split("\\n",-1);
            if(lines.length<2||lines.length>10||!"MAP BRIDGES1".equals(lines[0])||!lines[1].matches("[0-9]{1,20}"))return null;
            List<Item> items=new ArrayList<>();Set<Integer> ids=new HashSet<>();
            try{
                for(int i=2;i<lines.length;i++){
                    String[] row=lines[i].split("\\t",-1);if(row.length!=16)return null;
                    int id=Integer.parseInt(row[0]),flags=Integer.parseInt(row[1]);
                    if(id<1000||id>1000000||flags<0||flags>3||!ids.add(id))return null;
                    double[] v=new double[14];for(int j=0;j<v.length;j++)v[j]=Double.parseDouble(row[j+2]);
                    Item item=new Item(id,flags,v);if(!item.valid(v))return null;items.add(item);
                }
            }catch(NumberFormatException ex){return null;}
            return new MapBridges(lines[1],items);
        }
        String payload(Item item,double[] values){
            if(!items.contains(item)||!item.valid(values))throw new IllegalArgumentException("Invalid bridge settings");
            return "[\""+revision+"\","+item.id+","+numbers(values)+"]";
        }
        String selection(Item item){return "[\""+revision+"\","+item.id+"]";}
    }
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
                    case "ride_height":return new int[]{0,60};
                    case "spring":return new int[]{60,150};case "travel":return new int[]{75,125};
                    case "damping":return new int[]{70,150};case "grip":return new int[]{80,120};
                    case "steering":return new int[]{-100,150};case "drive":return new int[]{0,100};case "brake":return new int[]{0,150};
                }break;
            case "actuator_config":
                switch(key){
                    case "range":return new int[]{25,100};case "speed":case "force":return new int[]{50,150};
                    case "initial":return new int[]{0,100};
                }break;
            case "suspension_joint":
                if(key.equals("angle_deg"))return new int[]{5,60};
                if(key.equals("joint_strength"))return new int[]{25,200};
                break;
            case "weapon_config":if(key.equals("group"))return new int[]{1,4};break;
        }
        return null;
    }
    static String[] tuningChoices(String kind,String key){
        if(!"transmission".equals(kind))return null;
        switch(key){
            case "mode":return new String[]{"direct","auto","manual"};
            case "profile":return new String[]{"road","crawl","sport"};
            case "steering_mode":return new String[]{"axle","differential","tracked"};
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
    static final int DOCK_MIN_DP=240,DOCK_MAX_DP=300,DOCK_MIN_HEIGHT_DP=180;
    static int dockWidth(int width,int height){
        if(width<800||height<DOCK_MIN_HEIGHT_DP)return 0;
        int panel=Math.min(DOCK_MAX_DP,Math.min(width*30/100,width-480));
        return panel>=DOCK_MIN_DP?panel:0;
    }
    static int dockHeight(int safeHeight,int top,int bottom,int gap){
        return Math.max(0,safeHeight-Math.max(0,top)-Math.max(0,bottom)-2*Math.max(0,gap));
    }
    static int filterCount(int category,int sort,boolean favorites){
        return (category!=0?1:0)+(sort!=0?1:0)+(favorites?1:0);
    }
}
