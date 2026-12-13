package com.dpsmpx.craftyvehicles.nativepreview;

// Display-only formatting; identifiers and source reports remain unchanged.
final class ReportText {
    private ReportText() {}
    static String localizedDesignReport(String raw,boolean russian){
        StringBuilder report=new StringBuilder();
        for(String row:raw.split("\n")){
            int colon=row.indexOf(": ");
            if(report.length()>0)report.append('\n');
            if(colon<0)report.append(UiLanguage.text(row,russian));
            else report.append(UiLanguage.text(row.substring(0,colon),russian)).append(": ").append(UiLanguage.text(row.substring(colon+2),russian));
        }
        return report.toString();
    }
    static String briefNumber(String number){
        double value=Double.parseDouble(number);
        if(Double.isNaN(value)||Double.isInfinite(value))throw new NumberFormatException();
        return String.format(java.util.Locale.US,"%.2f",value);
    }
}
