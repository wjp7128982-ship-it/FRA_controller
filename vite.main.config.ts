import { defineConfig } from 'vite';

// https://vitejs.dev/config
export default defineConfig({
  build: {
    rollupOptions: {
      // 关键修改：将 parser-readline 加入外部排除列表，防止 Vite 尝试打包它
      external: ['serialport', 'electron', '@serialport/parser-readline'], 
    },
  },
  resolve: {
    // Some libraries use the browser field in package.json which can cause issues in Electron main process
    mainFields: ['module', 'jsnext:main', 'jsnext', 'main'],
  },
});