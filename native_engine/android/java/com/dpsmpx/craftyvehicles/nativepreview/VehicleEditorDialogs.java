package com.dpsmpx.craftyvehicles.nativepreview;

import android.app.Activity;
import android.app.AlertDialog;
import android.graphics.Typeface;
import android.view.*;
import android.widget.*;
import com.dpsmpx.craftyvehicles.ui.CvPalette;
import java.util.function.*;

// Forms preserve the existing checked payloads, limits and previews.
// The original position predicate intentionally differs from inspector mode.
final class VehicleEditorDialogs extends EditorDialogUi {
    private final BooleanSupplier positionAllowed;
    private final IntFunction<OrientationControl> orientation;
    VehicleEditorDialogs(Activity host,Function<String,String> translate,Function<String[],String[]> labels,
        BooleanSupplier allowed,BooleanSupplier positionAllowed,BiConsumer<String,String> command,
        Consumer<String> message,Runnable clearInput,Buttons buttons,IntFunction<OrientationControl> orientation){
        super(host,translate,labels,allowed,command,message,clearInput,buttons);
        this.positionAllowed=positionAllowed;this.orientation=orientation;
    }

    void elementPositionDialog(String raw){
        String[] p=raw.split("\t",-1);if(p.length!=6)return;
        int[] old=new int[6];try{for(int i=0;i<6;i++)old[i]=Integer.parseInt(p[i]);}catch(NumberFormatException e){return;}
        if(old[0]<0||old[0]>1||old[1]<1||old[5]<0||old[5]>23)return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);
        TextView units=new TextView(host);units.setText(tr(old[0]==1?"Quarter-grid units":"Grid coordinates"));form.addView(units);
        EditText[] fields=new EditText[3];
        for(int i=0;i<3;i++){EditText field=new EditText(host);field.setSingleLine(true);field.setHint(new String[]{"X","Y","Z"}[i]);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);field.setText(Integer.toString(old[i+2]));form.addView(field);fields[i]=field;}
        OrientationControl yaw=orientation.apply(old[5]);
        if(old[0]==0)form.addView(yaw);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        new AlertDialog.Builder(host).setTitle(tr("Edit selected position")+" #"+old[1]).setView(scroll).setPositiveButton(tr("Apply"),(d,w)->{
            if(!positionAllowed.getAsBoolean())return;
            try{
                int x=Integer.parseInt(fields[0].getText().toString()),y=Integer.parseInt(fields[1].getText().toString()),z=Integer.parseInt(fields[2].getText().toString());
                editCommand("element_move","["+old[0]+","+old[1]+","+old[2]+","+old[3]+","+old[4]+","+old[5]+","+x+","+y+","+z+","+(old[0]==0?yaw.getValue():0)+"]");
            }catch(NumberFormatException e){editorMessage("Invalid element position");}
        }).setNegativeButton(tr("Cancel"),null).show();
    }

    void transformSelection(){
        if(!allowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        Spinner mode=new Spinner(host);mode.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(new String[]{"Move selection","Copy selection","Rotate selection"})));
        mode.setContentDescription(tr("Transform selection"));form.addView(mode);
        LinearLayout rotate=new LinearLayout(host);rotate.setOrientation(LinearLayout.VERTICAL);
        TextView axisLabel=new TextView(host);axisLabel.setText(tr("Rotation axis"));rotate.addView(axisLabel);
        Spinner axis=new Spinner(host);axis.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,new String[]{"X","Y","Z"}));axis.setSelection(1);rotate.addView(axis);
        TextView turnLabel=new TextView(host);turnLabel.setText(tr("Rotation angle"));rotate.addView(turnLabel);
        Spinner angle=new Spinner(host);angle.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,new String[]{"90°","180°","270°"}));rotate.addView(angle);
        form.addView(rotate);
        TextView coords=new TextView(host);form.addView(coords);
        LinearLayout row=new LinearLayout(host);EditText[] fields=new EditText[3];String[] axes={"X","Y","Z"};
        for(int i=0;i<3;i++){
            EditText field=new EditText(host);field.setSingleLine(true);field.setHint(axes[i]);field.setContentDescription(axes[i]);
            field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(4)});
            field.setText(i==0?"3":"0");fields[i]=field;row.addView(field,new LinearLayout.LayoutParams(0,-2,1));
        }
        form.addView(row);
        int[] prior={-1};
        mode.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View view,int position,long id){
                rotate.setVisibility(position==2?View.VISIBLE:View.GONE);
                coords.setText(tr(position==2?"Pivot (grid coordinates)":"Translation (grid cells)"));
                if(prior[0]!=position){for(int i=0;i<3;i++){fields[i].setText(position!=2&&i==0?"3":"0");fields[i].setError(null);}prior[0]=position;}
            }
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("Transform selection")).setView(scroll).setPositiveButton(tr("Preview"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            int kind=mode.getSelectedItemPosition();
            int[] at=new int[3];boolean valid=true;
            for(int i=0;i<3;i++)try{at[i]=Integer.parseInt(fields[i].getText().toString().trim());}
                catch(NumberFormatException ex){fields[i].setError(tr("Invalid offset"));valid=false;}
            if(!valid)return;
            if(!EditorUiState.transformCoordinates(kind,at[0],at[1],at[2])){
                coords.setText(tr("Coordinates outside allowed range"));return;
            }
            String xyz=at[0]+","+at[1]+","+at[2];
            dialog.dismiss();
            if(kind==2)editCommand("group_rotate_preview","["+axis.getSelectedItemPosition()+","+(angle.getSelectedItemPosition()+1)+","+xyz+"]");
            else editCommand(kind==1?"group_copy_preview":"group_move_preview","["+xyz+"]");
        });
    }

    void tuningDialog(String message){
        if(!allowed.getAsBoolean())return;
        String[] rows=message.substring("TUNING\n".length()).split("\n",-1);
        String[] header=rows[0].split("\t",-1);if((header.length!=2&&header.length!=3)||rows.length<2||rows.length>12)return;
        final int id,partner;
        try{id=Integer.parseInt(header[0]);partner=header.length==3?Integer.parseInt(header[2]):0;
            if(id<1||id>100000000||partner<0||partner>100000000||partner==id||(header.length==3&&(partner==0||!"wheel_config".equals(header[1]))))return;
        }catch(NumberFormatException ex){return;}
        final String kind=header[1];
        ScrollView scroll=new ScrollView(host);LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));scroll.addView(form);
        java.util.ArrayList<String> keys=new java.util.ArrayList<>();
        java.util.ArrayList<View> inputs=new java.util.ArrayList<>();
        org.json.JSONObject original=new org.json.JSONObject();
        for(int i=1;i<rows.length;i++){
            String[] pair=rows[i].split("\t",-1);if(pair.length!=2||keys.contains(pair[0])||!SelectionInspector.tuningValue(kind,pair[0],pair[1])){editorMessage("Invalid tuning");return;}
            String key=pair[0],value=pair[1];keys.add(key);
            TextView label=new TextView(host);int[] range=SelectionInspector.tuningBounds(kind,key);
            label.setText(tr("tuning_"+key)+(range==null?"":" ("+range[0]+"…"+range[1]+")"));form.addView(label);
            String[] choices=SelectionInspector.tuningChoices(kind,key);
            try{
                if(choices!=null){
                    Spinner spin=new Spinner(host);spin.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(choices)));
                    spin.setSelection(java.util.Arrays.asList(choices).indexOf(value));spin.setContentDescription(tr("tuning_"+key));
                    form.addView(spin);inputs.add(spin);original.put(key,value);
                }else if(SelectionInspector.tuningBoolean(kind,key)){
                    CheckBox box=new CheckBox(host);box.setChecked(Boolean.parseBoolean(value));box.setContentDescription(tr("tuning_"+key));
                    form.addView(box);inputs.add(box);original.put(key,Boolean.parseBoolean(value));
                }else{
                    EditText field=new EditText(host);field.setSingleLine(true);field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
                    int n=(int)Double.parseDouble(value);field.setText(Integer.toString(n));form.addView(field);inputs.add(field);original.put(key,n);
                }
            }catch(org.json.JSONException ex){editorMessage("Invalid tuning");return;}
        }
        final CheckBox pair=new CheckBox(host);
        if(partner!=0){pair.setText(tr("Apply suspension settings to axle pair")+" #"+partner);form.addView(pair);}
        TextView note=new TextView(host);note.setTextColor(CvPalette.MUTED);note.setText(tr("tuning_note_"+kind));form.addView(note);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr("tuning_"+kind)+" #"+id).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            try{
                org.json.JSONObject obj=new org.json.JSONObject();
                for(int i=0;i<keys.size();i++){
                    String key=keys.get(i);View input=inputs.get(i);Object value;
                    if(input instanceof Spinner)value=SelectionInspector.tuningChoices(kind,key)[((Spinner)input).getSelectedItemPosition()];
                    else if(input instanceof CheckBox)value=((CheckBox)input).isChecked();
                    else{
                        EditText field=(EditText)input;String raw=field.getText().toString().trim();
                        if(!SelectionInspector.tuningValue(kind,key,raw)){field.setError(tr("Invalid tuning"));return;}
                        value=(int)Double.parseDouble(raw);
                    }
                    obj.put(key,value);
                }
                dialog.dismiss();editCommand("tune_set_checked","["+id+","+org.json.JSONObject.quote(kind)+","+original.toString()+","+obj.toString()+(partner!=0&&pair.isChecked()?","+partner:"")+"]");
            }catch(org.json.JSONException|NumberFormatException ex){note.setText(tr("Invalid tuning"));}
        });
    }

    void connectionProfile(SelectionInspector existing){
        if(!allowed.getAsBoolean())return;
        final boolean edit=existing!=null;
        final boolean flexEdit=edit&&existing.has(SelectionInspector.FLEX_PROFILE);
        if(edit&&!flexEdit&&!existing.has(SelectionInspector.BEAM_PROFILE))return;
        String[] names={"Beam","Spring","Rope","Damper"},commands={"beam","spring","rope","damper"};
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        Spinner type=new Spinner(host);type.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(names)));
        type.setSelection(flexEdit?SelectionInspector.flexKind(existing.name)+1:0);type.setEnabled(!edit);
        type.setContentDescription(tr("Connection type"));form.addView(type);
        LinearLayout beam=new LinearLayout(host);beam.setOrientation(LinearLayout.VERTICAL);
        String[] materials={"Steel","Aluminium","Composite"},sections={"Light","Standard","Heavy"};
        Spinner mat=new Spinner(host),sec=new Spinner(host);
        mat.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(materials)));
        sec.setAdapter(new ArrayAdapter<String>(host,android.R.layout.simple_spinner_dropdown_item,tr(sections)));
        if(edit&&!flexEdit){mat.setSelection(Integer.parseInt(existing.properties.get("Material")));sec.setSelection(Integer.parseInt(existing.properties.get("Section")));}else sec.setSelection(1);
        TextView ml=new TextView(host);ml.setText(tr("Material"));beam.addView(ml);beam.addView(mat);
        TextView sl=new TextView(host);sl.setText(tr("Section"));beam.addView(sl);beam.addView(sec);form.addView(beam);
        LinearLayout flex=new LinearLayout(host);flex.setOrientation(LinearLayout.VERTICAL);
        String[] labels={"Free length (m)","Stiffness (N/m)","Damping (N s/m)","Maximum force (N)","Break force (N)"};
        EditText[] fields=new EditText[5];
        for(int i=0;i<fields.length;i++){
            TextView label=new TextView(host);label.setText(tr(labels[i]));flex.addView(label);
            fields[i]=new EditText(host);fields[i].setSingleLine(true);fields[i].setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_DECIMAL);
            fields[i].setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(32)});flex.addView(fields[i]);
        }
        form.addView(flex);
        TextView note=new TextView(host);note.setTextColor(CvPalette.MUTED);note.setText(tr(edit?"Connection endpoints are preserved.":"Choose two nodes after applying the profile."));form.addView(note);
        int[] previous={-1};
        Runnable refresh=()->{
            int mode=type.getSelectedItemPosition();
            beam.setVisibility(mode==0?View.VISIBLE:View.GONE);flex.setVisibility(mode==0?View.GONE:View.VISIBLE);
            if(mode>0&&previous[0]!=mode){
                double[] values=flexEdit?existing.flexValues():new double[]{1,mode==1?800:0,mode==2?0:80,4000,8000};
                for(int i=0;i<5;i++){fields[i].setText(java.math.BigDecimal.valueOf(values[i]).stripTrailingZeros().toPlainString());fields[i].setError(null);}
                fields[1].setEnabled(mode==1);fields[2].setEnabled(mode!=2);
            }
            previous[0]=mode;
        };
        type.setOnItemSelectedListener(new android.widget.AdapterView.OnItemSelectedListener(){
            public void onItemSelected(android.widget.AdapterView<?> parent,View view,int position,long id){refresh.run();}
            public void onNothingSelected(android.widget.AdapterView<?> parent){}
        });
        refresh.run();ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog dialog=new AlertDialog.Builder(host).setTitle(tr(edit?"Connection profile":"New connection")).setView(scroll).setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null).create();
        dialog.show();dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            int mode=type.getSelectedItemPosition();String command,payload;
            if(mode==0){
                command=edit?"beam_profile_checked":"beam";
                payload="["+(edit?existing.id+",":"")+mat.getSelectedItemPosition()+","+sec.getSelectedItemPosition()+"]";
            }else{
                double[] values=new double[5];
                for(int i=0;i<5;i++)try{values[i]=Double.parseDouble(fields[i].getText().toString().trim().replace(',','.'));}
                catch(NumberFormatException ex){fields[i].setError(tr("Invalid number"));return;}
                if(!SelectionInspector.validFlex(mode-1,values)){note.setText(tr("Invalid link limits or parameters"));return;}
                command=edit?"flex_profile_checked":commands[mode];
                payload=edit?existing.flexPayload(values):"["+SelectionInspector.numbers(values)+"]";
            }
            dialog.dismiss();editCommand(command,payload);
        });
    }

    void placementDialog(String raw){
        EditorUiState.Placement state=EditorUiState.Placement.parse(raw);
        if(state==null){editorMessage("Invalid placement settings");return;}
        if(!allowed.getAsBoolean())return;
        LinearLayout form=new LinearLayout(host);form.setOrientation(LinearLayout.VERTICAL);form.setPadding(dp(12),dp(8),dp(12),dp(8));
        OrientationControl angles=orientation.apply(state.orientation);form.addView(angles);
        NumberPicker layers=new NumberPicker(host);layers.setMinValue(0);layers.setMaxValue(16);layers.setValue(state.layer);layers.setWrapSelectorWheel(false);
        LinearLayout layerRow=new LinearLayout(host);layerRow.setGravity(Gravity.CENTER_VERTICAL);
        TextView layerLabel=new TextView(host);layerLabel.setText(tr("Placement layer"));layerLabel.setTextColor(CvPalette.TEXT);layerRow.addView(layerLabel,new LinearLayout.LayoutParams(0,-2,1));
        layers.setContentDescription(tr("Placement layer"));layerRow.addView(layers);form.addView(layerRow);
        CheckBox grid=new CheckBox(host);grid.setText(tr("Show construction grid"));grid.setChecked(state.grid);
        CheckBox mirror=new CheckBox(host);mirror.setText(tr("Mirror placement on X"));mirror.setChecked(state.mirror);
        CheckBox precise=new CheckBox(host);precise.setText(tr("Require placement preview"));precise.setChecked(state.precise);
        form.addView(grid);form.addView(mirror);form.addView(precise);
        TextView coords=new TextView(host);coords.setText(tr("Grid coordinates")+" (X/Z: −16…16; Y: 0…16)");coords.setTextColor(CvPalette.TEXT);form.addView(coords);
        LinearLayout row=new LinearLayout(host);EditText[] fields=new EditText[3];
        int[] positions={state.x,state.y,state.z};String[] axes={"X","Y","Z"};
        for(int i=0;i<3;i++){
            EditText field=new EditText(host);field.setSingleLine(true);field.setHint(axes[i]);field.setContentDescription(axes[i]);
            field.setInputType(android.text.InputType.TYPE_CLASS_NUMBER|android.text.InputType.TYPE_NUMBER_FLAG_SIGNED);
            field.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(4)});
            field.setText(Integer.toString(positions[i]));field.setEnabled(state.part);fields[i]=field;row.addView(field,new LinearLayout.LayoutParams(0,-2,1));
        }
        form.addView(row);
        TextView note=new TextView(host);note.setTextColor(CvPalette.MUTED);
        note.setText(tr(state.part?"Preview coordinates stages a part without placing it.":"Choose a part first"));form.addView(note);
        ScrollView scroll=new ScrollView(host);scroll.addView(form);
        AlertDialog.Builder builder=new AlertDialog.Builder(host).setTitle(tr("Placement settings")).setView(scroll)
            .setPositiveButton(tr("Apply"),null).setNegativeButton(tr("Cancel"),null);
        if(state.part)builder.setNeutralButton(tr("Preview coordinates"),null);
        AlertDialog dialog=builder.create();dialog.show();
        java.util.function.Consumer<Boolean> submit=stage->{
            if(!allowed.getAsBoolean()){dialog.dismiss();return;}
            layers.clearFocus();int x=0,y=0,z=0;
            if(stage){
                int[] v=new int[3];boolean valid=true;
                for(int i=0;i<3;i++){
                    try{
                        v[i]=Integer.parseInt(fields[i].getText().toString().trim());
                        if(v[i]<(i==1?0:-16)||v[i]>16)throw new NumberFormatException();
                    }catch(NumberFormatException ex){fields[i].setError(tr("Invalid placement coordinates"));valid=false;}
                }
                if(!valid)return;
                x=v[0];y=v[1];z=v[2];
            }
            String payload=EditorUiState.Placement.payload(angles.getValue(),layers.getValue(),grid.isChecked(),mirror.isChecked(),precise.isChecked(),stage,x,y,z);
            dialog.dismiss();editCommand("placement_apply",payload);
        };
        dialog.getButton(AlertDialog.BUTTON_POSITIVE).setOnClickListener(v->submit.accept(false));
        if(state.part)dialog.getButton(AlertDialog.BUTTON_NEUTRAL).setOnClickListener(v->submit.accept(true));
    }
}
