package dev.metin2local.portable;

import java.nio.charset.StandardCharsets;
import java.security.GeneralSecurityException;
import java.util.Arrays;
import javax.crypto.spec.SecretKeySpec;

public final class SavedLoginTest {
    @FunctionalInterface
    private interface Attempt {void run() throws GeneralSecurityException;}
    private static void check(boolean condition,String description) {
        if(!condition)throw new AssertionError(description);
    }
    private static void rejects(Attempt attempt) {
        try {
            attempt.run();
        } catch(GeneralSecurityException expected) {
            return;
        }
        throw new AssertionError("Unexpectedly opened an invalid login record");
    }

    public static void main(String[] args) throws GeneralSecurityException {
        SecretKeySpec key=new SecretKeySpec(new byte[32],"AES");
        byte[] wrongKey=new byte[32];
        wrongKey[0]=1;
        byte[] password="qa-password".getBytes(StandardCharsets.UTF_8);
        String server="127.0.0.1:11000/11011", user="qa-user";
        byte[] record=SavedLogin.seal(server,user,password,key);
        byte[] second=SavedLogin.seal(server,user,password,key);
        check(record.length==12+16+password.length,"nonce and tag framing");
        check(!Arrays.equals(Arrays.copyOf(record,12),Arrays.copyOf(second,12)),"fresh nonce per login save");
        check(Arrays.equals(SavedLogin.open(server,user,record,key),password),"credential round trip");
        rejects(()->SavedLogin.open("127.0.0.2:11000/11011",user,record,key));
        rejects(()->SavedLogin.open(server,"other-user",record,key));
        rejects(()->SavedLogin.open(server,user,record,new SecretKeySpec(wrongKey,"AES")));
        rejects(()->SavedLogin.open(server,user,Arrays.copyOf(record,28),key));
        byte[] tampered=record.clone();
        tampered[12]^=1;
        rejects(()->SavedLogin.open(server,user,tampered,key));
        rejects(()->SavedLogin.seal(server,user,new byte[17],key));
        System.out.println("PASS saved login: AES-GCM, fresh IV, server and user binding, wrong key and tampered data rejected");
    }
}
