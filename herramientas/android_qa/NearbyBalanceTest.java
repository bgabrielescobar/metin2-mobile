package dev.metin2local.portable;

public final class NearbyBalanceTest {
    public static void main(String[] args) {
        NearbyBalance left = new NearbyBalance(8,.65f,-.75f);
        NearbyBalance right = new NearbyBalance(8,.65f,.75f);
        NearbyBalance centre = new NearbyBalance(8,.65f,0f);
        if (left.left != .65f || left.right != .65f*.25f ||
                right.left != left.right || right.right != left.left ||
                centre.left != .65f || centre.right != .65f ||
                left.slot == right.slot || left.slot == centre.slot ||
                right.slot == centre.slot) throw new AssertionError("stereo balance");
        for (int i=-150;i<=150;i++) {
            NearbyBalance pair = new NearbyBalance(9,.5f,i/100f);
            if (pair.left < .125f || pair.right < .125f ||
                    Math.max(pair.left,pair.right) != .5f ||
                    pair.slot <= right.slot) throw new AssertionError("limits");
        }
        NearbyBalance invalid = new NearbyBalance(8,.5f,Float.NaN);
        if (invalid.left != invalid.right) throw new AssertionError("invalid camera");
        System.out.println("PASS 301 balances, opposite slots, centre, non-finite pan");
    }
}
