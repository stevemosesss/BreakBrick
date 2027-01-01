import java.awt.Graphics2D;
import java.awt.image.BufferedImage;
import javax.imageio.ImageIO;
import java.io.File;
import java.nio.file.Paths;

/* 离屏渲染布局截图：编辑器（放大网格）+ 游戏（收紧天花板）。 */
public class ShotLayout {
    private static void dump(Game g, String name) throws Exception {
        BufferedImage img = new BufferedImage(g.screenW, g.screenH, BufferedImage.TYPE_INT_RGB);
        Graphics2D dc = img.createGraphics();
        new Renderer(g).draw(dc, g.screenW, g.screenH, 1.0, 0, 0);
        dc.dispose();
        ImageIO.write(img, "png", new File(name));
        System.out.println("saved " + name);
    }

    public static void main(String[] args) throws Exception {
        // 编辑器：放大网格画面
        Game ge = new Game();
        Config.load(ge, Paths.get("levels.txt").toString());
        GameLogic.start(ge);
        ge.state = State.EDITOR;
        ge.edLevel = 0;
        ge.edRow = 6; ge.edCol = 20;
        ge.edBrush = 2;
        ge.edMsg = "已加载关卡 1";
        dump(ge, "shot_layout_editor.png");

        // 游戏：发球玩一会，看收紧的天花板
        Game gg = new Game();
        Config.load(gg, Paths.get("levels.txt").toString());
        GameLogic.start(gg);
        GameLogic.launch(gg);
        for (int i = 0; i < 260; i++) GameLogic.update(gg, Const.STEP_MS / 1000f);
        dump(gg, "shot_layout_game.png");
    }
}
