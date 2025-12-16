import type { ForgeConfig } from '@electron-forge/shared-types';
import { MakerSquirrel } from '@electron-forge/maker-squirrel';
import { MakerZIP } from '@electron-forge/maker-zip';
import { VitePlugin } from '@electron-forge/plugin-vite';

const config: ForgeConfig = {
  packagerConfig: {
    // 说明：serialport 为原生依赖；为确保安装版稳定运行，这里关闭 asar 打包
    // （否则需要确保 .node 正确解包到 app.asar.unpacked，且符号链接不会被丢弃）
    asar: false,
    // cnpm/pnpm 会创建大量符号链接；打包时解引用，确保依赖真正被复制进产物
    derefSymlinks: true,
    // @electron-forge/plugin-vite 默认只打包 /.vite；但我们主进程运行时需要 serialport（以及其依赖）在 node_modules 可被 require
    // 所以这里显式放行这些目录进入产物。
    ignore: (file) => {
      if (!file) return false;
      // 必须先放行 node_modules 目录本身，否则 packager 不会下钻扫描子目录
      if (file === '/node_modules') return false;
      const allowedPrefixes = [
        '/.vite',
        '/node_modules/serialport',
        '/node_modules/@serialport',
        '/node_modules/debug',
        '/node_modules/ms',
        '/node_modules/node-addon-api',
        '/node_modules/node-gyp-build',
        '/node_modules/electron-squirrel-startup',
      ];
      return !allowedPrefixes.some((p) => file.startsWith(p));
    },
  },
  rebuildConfig: {},
  makers: [
    new MakerSquirrel({
      authors: 'FRA',
    }),
    new MakerZIP({}, ['darwin']),
  ],
  plugins: [
    new VitePlugin({
      build: [
        {
          entry: 'src/main.ts',
          config: 'vite.main.config.ts',
        },
        {
          entry: 'src/preload.ts',
          config: 'vite.preload.config.ts',
        },
      ],
      renderer: [
        {
          name: 'main_window',
          config: 'vite.renderer.config.ts',
        },
      ],
    }),
  ],
};

export default config;