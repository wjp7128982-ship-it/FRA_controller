Developer setup & common commands

1. Install dependencies (use cnpm/pnpm/npm as preferred)

```powershell
cnpm install --registry=https://registry.npmmirror.com
```

2. Run the app

```powershell
npm start
# or
cnpm start
```

3. Run ESLint check

```powershell
npx eslint --ext .ts,.tsx src
```

4. Auto-fix ESLint issues

```powershell
npx eslint --ext .ts,.tsx src --fix
```

5. Format with Prettier

```powershell
npx prettier --write "src/**/*.{ts,tsx,js,jsx,json,css,md}"
```

6. Run tests (if configured)

```powershell
npm test
```

Notes
- We added ESLint and Prettier configs in the repo. If you haven't installed dev dependencies, run step 1 first.
- If you want me to run lint/format-based fixes automatically, run the commands above locally and paste any failing outputs here; I will create patches to address them.
