package com.dpsmpx.craftyvehicles.nativepreview;
import java.util.*;

final class PartCatalog {
    static final String[] CATEGORIES={"All parts","Favorites","Recently used","Structure and cab","Drive and wheels","Mechanisms and freight","Power and electricity","Sensors and logic","Combat and armor"};
    static final int RECENT_LIMIT=12;
    static final String[] SORTS={"Catalog order","Name A–Z","Lightest first","Heaviest first"};
    static int normalizeSort(int sort){return sort>=0&&sort<SORTS.length?sort:0;}
    static final class Part {
        final String id,name,category,dimensions; final double mass;
        Part(String id,String name,String category,String dimensions,double mass){
            this.id=id;this.name=name;this.category=category;this.dimensions=dimensions;this.mass=mass;
        }
    }
    interface Translate {String label(String key);}
    final List<Part> parts;
    private final Map<String,Part> index;
    private PartCatalog(Map<String,Part> rows){
        index=Collections.unmodifiableMap(new LinkedHashMap<>(rows));
        parts=Collections.unmodifiableList(new ArrayList<>(rows.values()));
    }
    static PartCatalog parse(String raw){
        LinkedHashMap<String,Part> rows=new LinkedHashMap<>();
        if(raw==null||raw.length()>131072)return new PartCatalog(rows);
        for(String row:raw.split("\n")){
            String[] p=row.split("\t",-1);
            if(p.length!=5||!p[0].matches("[a-zA-Z0-9_]{1,64}")||p[1].isEmpty()||p[1].length()>128||p[3].isEmpty()||p[3].length()>48)continue;
            if(!Arrays.asList(CATEGORIES).subList(3,CATEGORIES.length).contains(p[2])||rows.containsKey(p[0]))continue;
            try{
                double mass=Double.parseDouble(p[4]);
                if(!Double.isFinite(mass)||mass<0)continue;
                rows.put(p[0],new Part(p[0],p[1],p[2],p[3],mass));
            }catch(NumberFormatException ignored){}
        }
        return new PartCatalog(rows);
    }
    Set<String> validFavorites(Set<String> stored){
        Set<String> result=new HashSet<>(stored);result.retainAll(index.keySet());return result;
    }
    List<String> recent(String saved){
        List<String> result=new ArrayList<>();
        if(saved==null||saved.length()>4096)return result;
        for(String id:saved.split(","))if(index.containsKey(id)&&!result.contains(id)&&result.size()<RECENT_LIMIT)result.add(id);
        return result;
    }
    List<String> remember(List<String> previous,String id){
        List<String> result=new ArrayList<>();
        if(index.containsKey(id))result.add(id);
        for(String old:previous)if(index.containsKey(old)&&!result.contains(old)&&result.size()<RECENT_LIMIT)result.add(old);
        return result;
    }
    SearchIndex prepare(Translate translate){return new SearchIndex(translate);}
    List<Part> filter(int category,String query,Set<String> favorites,List<String> recent,Translate translate){
        return filter(category,query,favorites,recent,translate,false,0);
    }
    List<Part> filter(int category,String query,Set<String> favorites,List<String> recent,Translate translate,boolean favoritesOnly,int sort){
        return prepare(translate).filter(category,query,favorites,recent,favoritesOnly,sort);
    }
    // A prepared index is scoped to the open browser and its language.
    // Favorites/recent are mutable inputs, not cached search criteria.
    final class SearchIndex {
        private final Map<String,String> labels=new HashMap<>(),haystacks=new HashMap<>(),categories=new HashMap<>();
        private final java.text.Collator collator=java.text.Collator.getInstance(Locale.ROOT);
        SearchIndex(Translate translate){
            for(Part p:parts){
                String name=translate.label(p.name);
                String group=categories.get(p.category);
                if(group==null){group=translate.label(p.category);categories.put(p.category,group);}
                labels.put(p.id,name);
                haystacks.put(p.id,(p.id+" "+p.name+" "+name+" "+p.category+" "+group+" "+p.dimensions).toLowerCase(Locale.ROOT).replace('ё','е'));
            }
        }
        String label(Part p){return labels.get(p.id);}
        String categoryLabel(Part p){return categories.get(p.category);}
        List<Part> filter(int category,String query,Set<String> favorites,List<String> recent,boolean favoritesOnly,int sort){
            if(category<0||category>=CATEGORIES.length)category=0;
            String q=query==null?"":query.trim().toLowerCase(Locale.ROOT).replace('ё','е');
            String[] terms=q.isEmpty()?new String[0]:q.split("\\s+");
            List<Part> source=parts;
            if(category==2){
                source=new ArrayList<>();
                for(String id:recent){Part p=index.get(id);if(p!=null&&!source.contains(p))source.add(p);}
            }
            List<Part> result=new ArrayList<>();
            for(Part p:source){
                if((category==1||favoritesOnly)&&!favorites.contains(p.id))continue;
                if(category>=3&&!CATEGORIES[category].equals(p.category))continue;
                String hay=haystacks.get(p.id);
                boolean match=true;
                for(String term:terms)if(!hay.contains(term)){match=false;break;}
                if(match)result.add(p);
            }
            Comparator<Part> order;
            switch(normalizeSort(sort)){
                case 1:order=(a,b)->collator.compare(label(a),label(b));break;
                case 2:order=Comparator.comparingDouble(p->p.mass);break;
                case 3:order=Comparator.comparingDouble((Part p)->p.mass).reversed();break;
                default:return result;
            }
            result.sort(order.thenComparing(p->p.id));
            return result;
        }
    }
}
