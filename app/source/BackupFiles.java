package local.mx808.inspector.v17;
import android.content.Context;
import android.os.Environment;
import java.io.*;
import java.security.MessageDigest;
import java.util.Arrays;
import org.json.*;

final class BackupFiles {
    static File liveDirectory(Context context)throws Exception {
        if(!Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState()))throw new IOException("Writable tablet storage is unavailable.");
        File root=new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS),"MX808-5F-Backups");
        File dir=new File(root,context.getPackageName()+"-live");
        if(!dir.isDirectory()&&!dir.mkdirs())throw new IOException("Persistent backup folder could not be created.");
        return dir;
    }
    private static String sha(File file)throws Exception {
        MessageDigest md=MessageDigest.getInstance("SHA-256");
        FileInputStream in=new FileInputStream(file);
        try{byte[] bytes=new byte[4096];int n;while((n=in.read(bytes))!=-1)md.update(bytes,0,n);}finally{in.close();}
        StringBuilder out=new StringBuilder();for(byte b:md.digest())out.append(String.format(java.util.Locale.US,"%02x",b&255));return out.toString();
    }
    static synchronized File exportAll(Context context)throws Exception {
        if(!Environment.MEDIA_MOUNTED.equals(Environment.getExternalStorageState()))throw new IOException("Writable tablet storage is unavailable; original backups retained.");
        File source=new File(context.getFilesDir(),"backups");
        File[] files=source.listFiles();if(files==null)files=new File[0];Arrays.sort(files);
        File root=new File(Environment.getExternalStoragePublicDirectory(Environment.DIRECTORY_DOWNLOADS),"MX808-5F-Backups");
        File dir=new File(root,context.getPackageName()+"-"+System.currentTimeMillis());
        if(!dir.mkdirs())throw new IOException("Could not create a new export directory.");
        JSONArray records=new JSONArray();
        for(File file:files){
            if(!file.getName().matches("5f-before-[0-9]+\\.json"))continue;
            if(!file.isFile()||!file.getCanonicalFile().getParentFile().equals(source.getCanonicalFile())||file.length()>262144)throw new IOException("Unexpected backup file; originals retained.");
            String originalHash=sha(file);long size=file.length();File target=new File(dir,file.getName());
            if(!target.createNewFile())throw new IOException("Export destination already exists.");
            FileInputStream in=new FileInputStream(file);FileOutputStream out=new FileOutputStream(target);
            try{byte[] bytes=new byte[4096];int n;while((n=in.read(bytes))!=-1)out.write(bytes,0,n);out.getFD().sync();}finally{try{in.close();}finally{out.close();}}
            if(size!=target.length()||!originalHash.equals(sha(target))||!originalHash.equals(sha(file)))throw new IOException("Backup verification failed; originals retained.");
            JSONObject record=new JSONObject();record.put("name",file.getName());record.put("bytes",size);record.put("privateSourceSha256",originalHash);record.put("exportSha256",sha(target));record.put("exportedPath",target.getAbsolutePath());records.put(record);
        }
        JSONObject manifest=new JSONObject();manifest.put("schema",1);manifest.put("package",context.getPackageName());manifest.put("version",context.getPackageManager().getPackageInfo(context.getPackageName(),0).versionName);manifest.put("originalsRetained",true);manifest.put("records",records);
        File result=new File(dir,"manifest.json");if(!result.createNewFile())throw new IOException("Export manifest exists.");
        FileOutputStream out=new FileOutputStream(result);try{out.write(manifest.toString(2).getBytes("UTF-8"));out.getFD().sync();}finally{out.close();}
        return result;
    }
}
