package local.mx808.inspector.v17;
import android.app.Activity;
import android.os.Bundle;
import android.widget.TextView;
import java.io.File;
public final class BackupExportActivity extends Activity {
    @Override public void onCreate(Bundle state){
        super.onCreate(state);final TextView result=new TextView(this);result.setTextSize(20);result.setPadding(25,25,25,25);result.setText("Exporting this app's existing backups. No USB or vehicle access.");setContentView(result);
        new Thread(new Runnable(){public void run(){
            String message;try{File file=BackupFiles.exportAll(BackupExportActivity.this);message="Backup export verified. Originals retained.\n"+file.getAbsolutePath();}catch(Exception e){message="Backup export stopped; originals retained.\n"+e.getMessage();}
            final String text=message;runOnUiThread(new Runnable(){public void run(){result.setText(text);}});
        }},"Export owned backup files").start();
    }
}
