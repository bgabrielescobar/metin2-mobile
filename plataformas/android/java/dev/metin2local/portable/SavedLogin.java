package dev.metin2local.portable;

import android.content.Context;
import android.content.SharedPreferences;
import android.security.keystore.KeyGenParameterSpec;
import android.security.keystore.KeyProperties;
import android.util.Base64;

import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.security.KeyStore;
import java.util.Arrays;
import javax.crypto.Cipher;
import javax.crypto.KeyGenerator;
import javax.crypto.SecretKey;
import javax.crypto.spec.GCMParameterSpec;

/** A single opt-in login, authenticated for the server and username shown in the client. */
final class SavedLogin {
    private static final String ALIAS="metin2.quick-login.v1";
    private static final int IV_LENGTH=12;
    private static final int TAG_LENGTH=16;
    private final SharedPreferences prefs;

    SavedLogin(Context context) {
        prefs=context.getSharedPreferences("quick-login",Context.MODE_PRIVATE);
    }

    String username(String server) {
        if(!server.equals(prefs.getString("server","")))return "";
        String login=prefs.getString("username","");
        return login.length()<=30 && !prefs.getString("encrypted","").isEmpty()?login:"";
    }

    boolean save(String server,String username,byte[] password) {
        try {
            if(username.isEmpty() || username.length()>30 || password.length<1 || password.length>16)return false;
            byte[] record=seal(server,username,password,key(true));
            return prefs.edit().putString("server",server).putString("username",username)
                .putString("encrypted",Base64.encodeToString(record,Base64.NO_WRAP)).commit();
        } catch(GeneralSecurityException | java.io.IOException failure) {
            return false;
        } finally {
            Arrays.fill(password,(byte)0);
        }
    }

    byte[] read(String server,String username) {
        if(username.isEmpty() || !username.equals(username(server)))return null;
        try {
            String encoded=prefs.getString("encrypted","");
            if(encoded.length()>64)return null;
            byte[] record=Base64.decode(encoded,Base64.NO_WRAP);
            SecretKey secret=key(false);
            return secret==null?null:open(server,username,record,secret);
        } catch(GeneralSecurityException | java.io.IOException | IllegalArgumentException failure) {
            return null;
        }
    }

    boolean forget() {
        return prefs.edit().clear().commit();
    }

    static byte[] seal(String server,String username,byte[] password,SecretKey key) throws GeneralSecurityException {
        if(password.length<1 || password.length>16)throw new GeneralSecurityException("Invalid login size");
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.ENCRYPT_MODE,key);
        cipher.updateAAD(context(server,username));
        byte[] iv=cipher.getIV();
        if(iv.length!=IV_LENGTH)throw new GeneralSecurityException("Invalid login IV");
        byte[] encrypted=cipher.doFinal(password);
        byte[] record=Arrays.copyOf(iv,iv.length+encrypted.length);
        System.arraycopy(encrypted,0,record,iv.length,encrypted.length);
        return record;
    }

    static byte[] open(String server,String username,byte[] record,SecretKey key) throws GeneralSecurityException {
        if(record.length<IV_LENGTH+TAG_LENGTH+1 || record.length>IV_LENGTH+TAG_LENGTH+16)
            throw new GeneralSecurityException("Invalid saved login size");
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        cipher.init(Cipher.DECRYPT_MODE,key,new GCMParameterSpec(128,record,0,IV_LENGTH));
        cipher.updateAAD(context(server,username));
        return cipher.doFinal(record,IV_LENGTH,record.length-IV_LENGTH);
    }

    private static byte[] context(String server,String username) {
        return (server+"\n"+username).getBytes(StandardCharsets.UTF_8);
    }

    private static SecretKey key(boolean create) throws GeneralSecurityException,java.io.IOException {
        KeyStore store=KeyStore.getInstance("AndroidKeyStore");
        store.load(null);
        SecretKey existing=(SecretKey)store.getKey(ALIAS,null);
        if(existing!=null || !create)return existing;
        KeyGenerator generator=KeyGenerator.getInstance(KeyProperties.KEY_ALGORITHM_AES,"AndroidKeyStore");
        generator.init(new KeyGenParameterSpec.Builder(ALIAS,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
            .setBlockModes(KeyProperties.BLOCK_MODE_GCM)
            .setEncryptionPaddings(KeyProperties.ENCRYPTION_PADDING_NONE)
            .setKeySize(256)
            .build());
        return generator.generateKey();
    }
}
