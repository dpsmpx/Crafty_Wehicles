package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.content.Context;
import android.content.SharedPreferences;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import com.dpsmpx.craftyvehicles.ui.CvUiStyle;
import java.util.function.*;

// UI-thread owner of palette search, filters, favorites, dock and dialogs.
// Native catalog access, input clearing and command gates remain in Activity.
final class PartBrowserPanel {
    interface Buttons {Button create(String key,Runnable action,boolean primary);}
    private final Activity activity;
    private final Function<String,String> translate;
    private final Function<String[],String[]> labels;
    private final BooleanSupplier allowed;
    private final Runnable closeInspector,clearInput,refit;
    private final Supplier<FrameLayout> hud;
    private final Supplier<LinearLayout> hudTop,editorPanel;
    private final Supplier<SharedPreferences> prefs;
    private final Supplier<String> catalog;
    private final Buttons buttons,compactButtons;
    private final Function<String,LinearLayout.LayoutParams> compactParams;
    private final BiConsumer<Button,String> labelButton;
    private final BiConsumer<LinearLayout,String> note;
    private final BiConsumer<String,String> command;
    private boolean partExpanded;
    private Button partExpandButton;
    private String partSearch="";
    private int partCategory,partSort;
    private boolean partFavoritesOnly,partPinned;
    private View partDock;
    private EditText partSearchField;
    private AlertDialog partFilterDialog;
    private AlertDialog partDialog;
    private PartCatalog cachedParts;
    PartBrowserPanel(Activity activity,Function<String,String> translate,Function<String[],String[]> labels,
        BooleanSupplier allowed,Runnable closeInspector,Runnable clearInput,Runnable refit,
        Supplier<FrameLayout> hud,Supplier<LinearLayout> hudTop,Supplier<LinearLayout> editorPanel,
        Supplier<SharedPreferences> prefs,Supplier<String> catalog,Buttons buttons,Buttons compactButtons,
        Function<String,LinearLayout.LayoutParams> compactParams,BiConsumer<Button,String> labelButton,
        BiConsumer<LinearLayout,String> note,BiConsumer<String,String> command){
        this.activity=activity;this.translate=translate;this.labels=labels;this.allowed=allowed;
        this.closeInspector=closeInspector;this.clearInput=clearInput;this.refit=refit;this.hud=hud;
        this.hudTop=hudTop;this.editorPanel=editorPanel;this.prefs=prefs;this.catalog=catalog;
        this.buttons=buttons;this.compactButtons=compactButtons;this.compactParams=compactParams;
        this.labelButton=labelButton;this.note=note;this.command=command;
    }
    boolean docked(){return partDock!=null;}
    boolean open(){return partDock!=null||partDialog!=null;}
    boolean searchFocused(){return partSearchField!=null&&partSearchField.hasFocus();}
    void restorePin(boolean pinned){partPinned=pinned;}
    private String tr(String s){return translate.apply(s);}
    private String[] tr(String[] s){return labels.apply(s);}
    private int dp(float v){return Math.round(v*activity.getResources().getDisplayMetrics().density);}
    private boolean inspectorContext(){return allowed.getAsBoolean();}
    private void closeInspector(){closeInspector.run();}
    private void clearInput(){clearInput.run();}
    private void fitEditorControls(){refit.run();}
    private void editCommand(String name,String payload){command.accept(name,payload);}
    private Button menuButton(String key,Runnable action,boolean primary){return buttons.create(key,action,primary);}
    private Button compactHudButton(String key,Runnable action,boolean primary){return compactButtons.create(key,action,primary);}
    private LinearLayout.LayoutParams compactHudParams(String key){return compactParams.apply(key);}
    private void applyButtonLabel(Button button,String key){labelButton.accept(button,key);}
    private void menuNote(LinearLayout body,String key){note.accept(body,key);}

    void closePartBrowser(){
        if(partDock!=null&&hud.get()!=null)hud.get().removeView(partDock);
        partDock=null;partSearchField=null;partExpandButton=null;partExpanded=false;
        AlertDialog filters=partFilterDialog;partFilterDialog=null;if(filters!=null)filters.dismiss();
        AlertDialog old=partDialog;partDialog=null;if(old!=null)old.dismiss();fitEditorControls();
    }
    private int partWidth(){
        int w=hud.get().getWidth()-hud.get().getPaddingLeft()-hud.get().getPaddingRight();
        int h=SelectionInspector.dockHeight(hud.get().getHeight()-hud.get().getPaddingTop()-hud.get().getPaddingBottom(),hudTop.get().getMeasuredHeight(),editorPanel.get().getMeasuredHeight(),dp(2));
        return HudMetrics.partWidth(w,h,dp(420),dp(150),dp(720),partExpanded);
    }
    void layoutPartBrowser(){
        if(partDock==null)return;
        int width=partWidth();if(width==0){closePartBrowser();return;}
        int top=hudTop.get().getMeasuredHeight()+dp(4);
        int height=SelectionInspector.dockHeight(hud.get().getHeight()-hud.get().getPaddingTop()-hud.get().getPaddingBottom(),hudTop.get().getMeasuredHeight(),editorPanel.get().getMeasuredHeight(),dp(4));
        if(height<=0){closePartBrowser();return;}
        FrameLayout.LayoutParams old=(FrameLayout.LayoutParams)partDock.getLayoutParams();
        if(old.width!=width||old.height!=height||old.topMargin!=top){
            FrameLayout.LayoutParams lp=new FrameLayout.LayoutParams(width,height,Gravity.TOP|Gravity.LEFT);lp.topMargin=top;
            partDock.setLayoutParams(lp);
        }
    }
    void partBrowser(){
        if(!inspectorContext())return;
        if(partDock!=null||partDialog!=null){closePartBrowser();return;}
        closeInspector();clearInput();
        if(cachedParts==null||cachedParts.parts.isEmpty())cachedParts=PartCatalog.parse(catalog.get());
        final PartCatalog parts=cachedParts;
        final PartCatalog.SearchIndex partIndex=parts.prepare(this::tr);
        final java.text.DecimalFormat partMass=new java.text.DecimalFormat("0.##");
        final java.util.Set<String> favorites=parts.validFavorites(prefs.get().getStringSet("construction_favorites",java.util.Collections.emptySet()));
        final java.util.List<String> recent=parts.recent(prefs.get().getString("construction_recent",""));
        final boolean docked=partWidth()>0;
        LinearLayout form=new LinearLayout(activity);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(8),dp(4),dp(8),dp(4));
        form.setBackgroundColor(CvPalette.PANEL);form.setClickable(true);form.setFocusableInTouchMode(true);
        LinearLayout searchRow=new LinearLayout(activity);searchRow.setGravity(Gravity.CENTER_VERTICAL);
        EditText search=new EditText(activity);search.setSingleLine(true);search.setHint(tr("Search parts"));search.setText(partSearch);
        search.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(128)});
        search.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_EXTRACT_UI);partSearchField=search;
        search.setOnFocusChangeListener((v,focused)->{if(focused)clearInput();});searchRow.addView(search,new LinearLayout.LayoutParams(0,-2,1));
        final Button filterButton=menuButton("Filters",()->{},false);
        filterButton.setTextSize(12);filterButton.setMinHeight(dp(48));filterButton.setMinimumHeight(dp(48));filterButton.setPadding(dp(4),dp(2),dp(4),dp(2));
        searchRow.addView(filterButton,new LinearLayout.LayoutParams(-2,-2));
        if(docked){
            partExpandButton=compactHudButton("Expand parts catalog",()->{
                partExpanded=!partExpanded;applyButtonLabel(partExpandButton,partExpanded?"Collapse parts catalog":"Expand parts catalog");layoutPartBrowser();
            },false);searchRow.addView(partExpandButton,compactHudParams("Expand parts catalog"));
            Button close=compactHudButton("Close parts catalog",()->closePartBrowser(),false);searchRow.addView(close,compactHudParams("Close parts catalog"));
        }
        form.addView(searchRow,new LinearLayout.LayoutParams(-1,-2));
        TextView hint=new TextView(activity);hint.setTextColor(CvPalette.MUTED);hint.setTextSize(11);hint.setSingleLine(true);hint.setEllipsize(android.text.TextUtils.TruncateAt.END);form.addView(hint);
        GridView list=new GridView(activity);list.setNumColumns(GridView.AUTO_FIT);list.setColumnWidth(dp(148));list.setStretchMode(GridView.STRETCH_COLUMN_WIDTH);list.setHorizontalSpacing(dp(2));list.setVerticalSpacing(dp(2));form.addView(list,new LinearLayout.LayoutParams(-1,0,1));
        final java.util.ArrayList<PartCatalog.Part> visible=new java.util.ArrayList<>();
        final Runnable[] refresh=new Runnable[1];
        java.util.function.Consumer<PartCatalog.Part> choose=p->{
            if(!inspectorContext())return;
            java.util.List<String> updated=parts.remember(recent,p.id);recent.clear();recent.addAll(updated);
            prefs.get().edit().putString("construction_recent",android.text.TextUtils.join(",",recent)).apply();
            search.clearFocus();form.requestFocus();
            ((android.view.inputmethod.InputMethodManager)activity.getSystemService(Context.INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(search.getWindowToken(),0);
            if(!docked||!partPinned||partExpanded)closePartBrowser();else refresh[0].run();
            editCommand("part",p.id);
        };
        android.widget.BaseAdapter adapter=new android.widget.BaseAdapter(){
            public int getCount(){return visible.size();}
            public Object getItem(int position){return visible.get(position);}
            public long getItemId(int position){return position;}
            public View getView(int position,View convert,android.view.ViewGroup parent){
                PartCatalog.Part part=visible.get(position);
                LinearLayout row;
                TextView details;Button star;
                if(convert==null){
                    row=new LinearLayout(activity);row.setGravity(Gravity.CENTER_VERTICAL);row.setPadding(dp(4),dp(2),dp(4),dp(2));
                    details=new TextView(activity);details.setTextColor(CvPalette.TEXT);details.setTextSize(12);details.setMinHeight(dp(48));details.setGravity(Gravity.CENTER_VERTICAL);
                    row.addView(details,new LinearLayout.LayoutParams(0,-2,1));
                    star=new Button(activity);star.setTextSize(23);star.setMinWidth(0);star.setMinimumWidth(dp(48));star.setMinimumHeight(dp(48));
                    row.addView(star,new LinearLayout.LayoutParams(dp(48),-2));row.setTag(new View[]{details,star});
                }else{row=(LinearLayout)convert;View[] views=(View[])row.getTag();details=(TextView)views[0];star=(Button)views[1];}
                details.setText(partIndex.label(part)+"\n"+part.dimensions+" · "+partMass.format(part.mass)+" kg");
                details.setContentDescription(partIndex.label(part)+" · "+partIndex.categoryLabel(part)+" · "+part.dimensions+" · "+part.mass+" kg");
                details.setOnClickListener(v->choose.accept(part));
                boolean favorite=favorites.contains(part.id);star.setText(favorite?"★":"☆");star.setContentDescription(tr(favorite?"Remove from favorites":"Add to favorites")+" — "+partIndex.label(part));
                CvUiStyle.button(star,dp(8),dp(1),255,favorite,false);
                star.setOnClickListener(v->{
                    if(!favorites.remove(part.id))favorites.add(part.id);
                    prefs.get().edit().putStringSet("construction_favorites",new java.util.HashSet<>(favorites)).apply();refresh[0].run();
                });
                return row;
            }
        };
        list.setAdapter(adapter);
        refresh[0]=()->{
            partSearch=search.getText().toString();
            int active=SelectionInspector.filterCount(partCategory,partSort,partFavoritesOnly);
            filterButton.setText(tr("Filters")+(active>0?" ("+active+")":""));
            visible.clear();visible.addAll(partIndex.filter(partCategory,partSearch,favorites,recent,partFavoritesOnly,partSort));adapter.notifyDataSetChanged();
            hint.setText(visible.isEmpty()?tr("No matching parts"):tr(PartCatalog.CATEGORIES[Math.max(0,Math.min(partCategory,PartCatalog.CATEGORIES.length-1))])+" · "+visible.size()+"/"+parts.parts.size());
        };
        search.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){refresh[0].run();}
            public void afterTextChanged(android.text.Editable e){}
        });
        filterButton.setOnClickListener(v->{
            if(!inspectorContext()||partFilterDialog!=null)return;
            search.clearFocus();form.requestFocus();
            ((android.view.inputmethod.InputMethodManager)activity.getSystemService(Context.INPUT_METHOD_SERVICE)).hideSoftInputFromWindow(search.getWindowToken(),0);
            LinearLayout options=new LinearLayout(activity);options.setOrientation(LinearLayout.VERTICAL);options.setPadding(dp(12),dp(4),dp(12),dp(4));
            menuNote(options,"Part category");
            Spinner filter=new Spinner(activity);filter.setAdapter(new ArrayAdapter<String>(activity,android.R.layout.simple_spinner_dropdown_item,tr(PartCatalog.CATEGORIES)));
            filter.setSelection(Math.max(0,Math.min(PartCatalog.CATEGORIES.length-1,partCategory)));filter.setContentDescription(tr("Part category"));options.addView(filter,new LinearLayout.LayoutParams(-1,dp(48)));
            menuNote(options,"Sort parts");
            Spinner order=new Spinner(activity);order.setAdapter(new ArrayAdapter<String>(activity,android.R.layout.simple_spinner_dropdown_item,tr(PartCatalog.SORTS)));
            order.setSelection(PartCatalog.normalizeSort(partSort));order.setContentDescription(tr("Sort parts"));options.addView(order,new LinearLayout.LayoutParams(-1,dp(48)));
            CheckBox only=new CheckBox(activity);only.setText(tr("Favorites only"));only.setChecked(partFavoritesOnly);only.setMinimumHeight(dp(48));options.addView(only);
            CheckBox pin=new CheckBox(activity);pin.setText(tr("Keep open"));pin.setChecked(partPinned);pin.setMinimumHeight(dp(48));if(docked)options.addView(pin);
            ScrollView filterScroll=new ScrollView(activity);filterScroll.addView(options);
            AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr("Filters")).setView(filterScroll)
                .setPositiveButton(tr("Apply"),(d,w)->{
                    if(!inspectorContext()||partSearchField!=search)return;
                    partCategory=filter.getSelectedItemPosition();partSort=PartCatalog.normalizeSort(order.getSelectedItemPosition());partFavoritesOnly=only.isChecked();
                    if(docked){partPinned=pin.isChecked();prefs.get().edit().putBoolean("construction_palette_pin",partPinned).apply();}
                    refresh[0].run();
                }).setNeutralButton(tr("Reset filters"),(d,w)->{
                    if(!inspectorContext()||partSearchField!=search)return;
                    partCategory=0;partSort=0;partFavoritesOnly=false;search.setText("");refresh[0].run();
                }).setNegativeButton(tr("Cancel"),null).create();
            partFilterDialog=dialog;dialog.setOnDismissListener(d->{if(partFilterDialog==dialog)partFilterDialog=null;});
            dialog.show();
        });
        list.setOnItemClickListener((parent,v,position,id)->{if(position<visible.size())choose.accept(visible.get(position));});
        refresh[0].run();
        if(docked){
            partDock=form;hud.get().addView(form,new FrameLayout.LayoutParams(partWidth(),dp(180),Gravity.TOP|Gravity.LEFT));layoutPartBrowser();fitEditorControls();form.requestFocus();
        }else{
            AlertDialog dialog=new AlertDialog.Builder(activity).setTitle(tr("Browse parts")).setView(form).setNegativeButton(tr("Close"),null).create();
            partDialog=dialog;dialog.setOnDismissListener(d->{if(partDialog==dialog){partDialog=null;partSearchField=null;fitEditorControls();}});
            dialog.show();android.view.Window window=dialog.getWindow();
            if(window!=null){
                window.setLayout(-1,Math.max(dp(180),hud.get().getHeight()-dp(24)));
                window.setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_STATE_ALWAYS_HIDDEN|WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);
            }
            form.requestFocus();
        }
    }
}
