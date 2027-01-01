import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import javax.imageio.ImageIO;
import java.io.File;
import java.nio.file.Paths;

/* 离屏渲染截图：导出首页（含 14 种道具说明表），验证排版。 */
public class ShotMenu {
    public static void main(String[] args) throws Exception {
        Game g = new Game();
        Config.load(g, Paths.get("levels.txt").toString());
        g.state = State.MENU;
        g.menuSel = 0;

        BufferedImage img = new BufferedImage(g.screenW, g.screenH, BufferedImage.TYPE_INT_RGB);
        Graphics2D dc = img.createGraphics();
        new Renderer(g).draw(dc, g.screenW, g.screenH, 1.0, 0, 0);
        dc.dispose();
        ImageIO.write(img, "png", new File("shot_java_menu_new.png"));
        System.out.println("saved shot_java_menu_new.png");
    }
}
