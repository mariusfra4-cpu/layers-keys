import com.jbpraise.keygen.KeyCore;
import java.util.*;

// usage : java KeyCoreTest <graine hex> <code> <clé attendue (Go)> ...
public class KeyCoreTest {
    public static void main(String[] a) throws Exception {
        byte[] seed = new byte[32];
        for (int i = 0; i < 32; i++) seed[i] = (byte) Integer.parseInt(a[0].substring(2 * i, 2 * i + 2), 16);
        int bad = 0;
        for (int i = 1; i + 1 < a.length; i += 2) {
            String code = KeyCore.normalizeCode(a[i]);
            String k = KeyCore.makeKey(seed, code);
            boolean ok = k.equals(a[i + 1]);
            if (!ok) bad++;
            System.out.println((ok ? "OK  " : "ERREUR ") + code + " " + k);
        }
        // contrôle croisé avec l'Ed25519 du JDK
        java.security.KeyFactory kf = java.security.KeyFactory.getInstance("Ed25519");
        java.security.Signature s = java.security.Signature.getInstance("Ed25519");
        s.initSign(kf.generatePrivate(new java.security.spec.EdECPrivateKeySpec(java.security.spec.NamedParameterSpec.ED25519, seed)));
        byte[] msg = "LayersKeys|JBK-1234-ABCD-0000-FFFF".getBytes();
        s.update(msg);
        boolean same = Arrays.equals(s.sign(), KeyCore.sign(seed, msg));
        System.out.println(same ? "OK  accord avec le JDK" : "ERREUR désaccord avec le JDK");
        if (!same) bad++;
        // Spacepad : un code JBS (même entouré de texte WhatsApp, espaces insécables, tirets spéciaux) donne la clé que Spacepad accepte
        {
            int sp = 2;
            String code = KeyCore.normalizeCode("Mon code\u00a0: jbs\u20119f3a\u2011 07c1-b2e4-5d6O merci", KeyCore.CODE_PREFIX[sp]);
            String ks = code == null ? "" : KeyCore.makeKey(seed, code, KeyCore.MSG_PREFIXES[sp]);
            // clé vérifiée par le code C++ de Spacepad lui-même (spacepad/tests/Tests.cpp, graine de test 00..1f)
            String expected = "6TO7FQLB-LAWJG6ZD-K3UWXIMS-4DY25ZIA-G6IC4I2I-ZL42C56Z-FS77YM5E-H6G4ZDGM-QHK2SNUR-JA3PWE4B-WXXJHX7T-LKLJP6KI-JYUFSCQ";
            boolean testSeed = a[0].startsWith("000102030405");
            boolean ok = "JBS-9F3A-07C1-B2E4-5D60".equals(code) && (!testSeed || ks.equals(expected)) && KeyCore.NAMES[sp].equals("Spacepad");
            System.out.println((ok ? "OK  " : "ERREUR ") + "Spacepad : code JBS lu (texte WhatsApp), cle acceptee par Spacepad " + ks);
            if (!ok) bad++;
            // contrôle de la clé publique : la graine de test n'est pas celle de Spacepad -> refusée ; calcul identique au JDK
            boolean pubOk = !KeyCore.matchesSoftware(seed, sp) && KeyCore.matchesSoftware(seed, 1);
            System.out.println((pubOk ? "OK  " : "ERREUR ") + "controle : une graine qui n'est pas celle de Spacepad est reperee");
            if (!pubOk) bad++;
            // clé publique calculée par l'APK = celle du JDK (référence)
            final byte[] fixed = seed.clone();
            java.security.KeyPairGenerator g = java.security.KeyPairGenerator.getInstance("Ed25519");
            g.initialize(java.security.spec.NamedParameterSpec.ED25519, new java.security.SecureRandom() {
                @Override public void nextBytes(byte[] b) { System.arraycopy(fixed, 0, b, 0, b.length); }
            });
            byte[] der = g.generateKeyPair().getPublic().getEncoded();
            byte[] jdkPub = Arrays.copyOfRange(der, der.length - 32, der.length);
            boolean samePub = Arrays.equals(jdkPub, KeyCore.publicKey(seed));
            System.out.println((samePub ? "OK  " : "ERREUR ") + "cle publique identique au JDK");
            if (!samePub) bad++;
        }
        // normalisation
        String[] t = {"jbk-1a2b-3c4d-5e6f-7a8b", " JBK1A2B3C4D5E6F7A8B ", "Mon code : JBK-1A2B-3C4D-5E6F-7A8B merci", "JBK-ZZZZ"};
        for (String x : t) System.out.println("normalise [" + x + "] → " + KeyCore.normalizeCode(x));
        // mot de passe
        byte[] blob = KeyCore.lock(seed, "ABCD-EFGH-2345", new byte[16], new byte[12]);
        boolean u1 = Arrays.equals(KeyCore.unlock(blob, "abcd efgh 2345"), seed), u2 = KeyCore.unlock(blob, "ABCD-EFGH-2346") == null;
        System.out.println((u1 && u2) ? "OK  mot de passe" : "ERREUR mot de passe");
        if (!(u1 && u2)) bad++;
        System.exit(bad == 0 ? 0 : 1);
    }
}
