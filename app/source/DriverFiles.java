package local.mx808.inspector.v17;



import java.io.*;

import java.security.MessageDigest;



final class DriverFiles {

    private static final String UPDATED="D666553203DC137D7F9FB205E50FAC20E1B3C065202741D89188A6901611BDE4";

    private static final String BUNDLED="E87693B6D8CB9BDF646ACE42D67C05AF5179FA5258FA717B3707F9DB206AD035";

    private static final String BLUETOOTH="DA96C0AA191C6518CB9BE567D9D463FD2EC219C7D49A9A985D4B997CFC69658E";

    private static final String STL="9CCAB7920B40340DB9338D402B24B42AD9E7E10A5463D5837EB999F745063995";

    private static String hash(String path)throws Exception {

        if(path==null)throw new IOException("Missing library path");

        File file=new File(path);

        if(!file.isFile() || file.length()<1000 || file.length()>4000000)throw new IOException("Library missing or unexpected size: "+file.getName());

        MessageDigest digest=MessageDigest.getInstance("SHA-256");

        FileInputStream input=new FileInputStream(file);

        try {byte[] buffer=new byte[16384];int n;while((n=input.read(buffer))!=-1)digest.update(buffer,0,n);}

        finally{input.close();}

        char[] out=new char[64];char[] hex="0123456789ABCDEF".toCharArray();byte[] raw=digest.digest();

        for(int i=0;i<raw.length;i++){out[i*2]=hex[(raw[i]>>4)&15];out[i*2+1]=hex[raw[i]&15];}

        return new String(out);

    }

    static void verify(String pass,String stl,String bluetooth)throws Exception {

        String value=hash(pass);

        if(!value.equals(UPDATED) && !value.equals(BUNDLED))throw new IOException("Unrecognized pass-through library");

        if(!hash(stl).equals(STL))throw new IOException("Unrecognized STL dependency");

        if(!hash(bluetooth).equals(BLUETOOTH))throw new IOException("Unrecognized Autel Bluetooth dependency");

    }

}
