# Projeto Final — Nível Ouro (OpenMPI)

**Equipe 01:** Caio Barbosa Correa, Pedro Thiago Braga Alves, Yuri Gabriel Menezes Ferreira  
**Instituição:** Faculdade de Computação (FACOMP) — Universidade Federal do Pará (UFPA)

## Ambiente de Execução
- **Sistema Operacional:** Windows (PowerShell)
- **Compilador:** `g++` (`-std=c++17`, `-O3`)
- **Implementação MPI:** Microsoft MPI (`msmpi.lib` / `mpiexec`)
- **Semente de geração determinística:** `42`

## Compilação
Na pasta raiz do projeto:

```powershell
if (-not (Test-Path build)) { New-Item -ItemType Directory -Path build | Out-Null }
g++ -O3 -std=c++17 estoque/estoque_mpi.cpp -I"C:\Program Files (x86)\Microsoft SDKs\MPI\Include" -L"C:\Program Files (x86)\Microsoft SDKs\MPI\Lib\x64" -lmsmpi -o build/estoque_mpi.exe     