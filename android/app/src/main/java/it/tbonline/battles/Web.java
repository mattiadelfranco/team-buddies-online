package it.tbonline.battles;

import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;

/** One request to the server of the community's maps, for http::send (launcher/phone/android/system_android.cpp). */
final class Web {
    private static final int CONNECT_MS = 10_000, SILENCE_MS = 30_000;
    private static final int THE_END = -1, BROKEN = -2; // of read

    private final HttpURLConnection connection;
    private InputStream answer;

    Web(String method, String url, String token, byte[] body, boolean json) throws IOException {
        connection = (HttpURLConnection) new URL(url).openConnection();
        connection.setRequestMethod(method);
        connection.setConnectTimeout(CONNECT_MS);
        connection.setReadTimeout(SILENCE_MS);
        connection.setInstanceFollowRedirects(false); // the token would go with them
        connection.setRequestProperty("User-Agent", "TeamBuddiesLauncher");
        connection.setRequestProperty("Accept", "application/json");
        connection.setRequestProperty("Accept-Encoding", "identity");
        if (!token.isEmpty()) connection.setRequestProperty("Authorization", "Bearer " + token);
        if (body == null) return;
        connection.setRequestProperty("Content-Type", json ? "application/json" : "application/octet-stream");
        connection.setDoOutput(true);
        connection.setFixedLengthStreamingMode(body.length);
        try (OutputStream out = connection.getOutputStream()) {
            out.write(body);
        }
    }

    /** 0: no answer. */
    int status() {
        try {
            int status = connection.getResponseCode();
            answer = status < 400 ? connection.getInputStream() : connection.getErrorStream();
            return Math.max(status, 0);
        } catch (IOException e) {
            return 0;
        }
    }

    int read(byte[] part) {
        try {
            return answer == null ? THE_END : answer.read(part);
        } catch (IOException e) {
            return BROKEN;
        }
    }

    void close() {
        connection.disconnect();
    }
}
