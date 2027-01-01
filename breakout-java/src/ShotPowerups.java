import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import javax.imageio.ImageIO;
import java.io.File;
import java.nio.file.Paths;

/* 离屏渲染截图：构造带三种球数道具的游戏画面，导出 PNG，验证道具显示。 */
public class ShotPowerups {
    public static void main(String[] args) throws Exception {
        Game g = new Game();
        Config.load(g, Paths.get("levels.txt").toString());
        GameLogic.start(g);
        GameLogic.launch(g);

        // 在挡板上方放置三种新球数道具（镜像分裂/辐射/孢子 = 11/12/13）
        float[] xs = { g.screenW * 0.35f, g.screenW * 0.5f, g.screenW * 0.65f };
        int[] types = { 11, 12, 13 };
        int k = 0;
        for (PowerUp pu : g.powerups) {
            if (pu.active) continue;
            if (k >= types.length) break;
            pu.active = true;
            pu.type = types[k];
            pu.x = xs[k];
            pu.y = g.screenH * 0.62f;
            pu.vy = 0;
            k++;
        }

        BufferedImage img = new BufferedImage(g.screenW, g.screenH, BufferedImage.TYPE_INT_RGB);
        Graphics2D dc = img.createGraphics();
        new Renderer(g).draw(dc, g.screenW, g.screenH, 1.0, 0, 0);
        dc.dispose();
        ImageIO.write(img, "png", new File("shot_java_powerups.png"));
        System.out.println("saved shot_java_powerups.png");
    }
}
