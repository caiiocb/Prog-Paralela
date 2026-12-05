# Projeto Final Integrador — Paralelize! (Nível Bronze)

**Tema:** Gestão de Estoques (Auditoria de Movimentações, Valorização e Risco de Ruptura)  
**Equipe:** Equipe XX (substituir pelo número da equipe e nomes dos integrantes)  
**Linguagem:** C++17 com OpenMP  

---

## 1. Estrutura dos Arquivos

* `estoque_seq.cpp`: Implementação sequencial de referência (inclui gerador determinístico de dados e caso de validação).
* `estoque_omp.cpp`: Implementação paralela inicial em memória compartilhada utilizando OpenMP.
* `README.md`: Instruções de compilação, execução e validação.

---

## 2. Requisitos e Compilação

É necessário um compilador C++ com suporte a C++17 e OpenMP (ex.: `g++`).

```bash
# Compilar versão sequencial
g++ -O3 -std=c++17 estoque_seq.cpp -o estoque_seq

# Compilar versão OpenMP inicial
g++ -O3 -std=c++17 -fopenmp estoque_omp.cpp -o estoque_omp
```

---

## 3. Validação (Caso Pequeno e Divisão Não Uniforme)

O modo `--teste` executa um caso com **5 produtos** cuja resposta exata foi calculada analiticamente. Como $N = 5$ não é divisível por 2, 4 ou 8, esse teste também valida o comportamento com **divisão não uniforme de carga**.

**Saída esperada:**
* Valor Total Estoque: `277.5000`
* Total Perdas: `60.0000`
* Eventos Ruptura: `4`
* Produtos Críticos: `3`

**Comandos:**
```bash
./estoque_seq --teste
OMP_NUM_THREADS=1 ./estoque_omp --teste
OMP_NUM_THREADS=2 ./estoque_omp --teste
OMP_NUM_THREADS=4 ./estoque_omp --teste
```

---

## 4. Execução dos Tamanhos Experimentais

Os dados são gerados sinteticamente de forma reproduzível a partir do número de produtos (`N`) e de uma semente fixa (`42`).

* **Pequeno:** `N = 10000`, semente `42`
* **Médio:** `N = 100000`, semente `42`
* **Grande:** `N = 500000`, semente `42`

**Exemplos de execução:**
```bash
# Sequencial (entrada média)
./estoque_seq 100000 42

# OpenMP com 4 threads (entrada média)
OMP_NUM_THREADS=4 ./estoque_omp 100000 42
```

*Nota de validação:* Os contadores inteiros (`Eventos Ruptura` e `Produtos Criticos`) devem apresentar igualdade exata. Para valores de ponto flutuante (`Valor Total Estoque` e `Total Perdas`), admite-se tolerância numérica de $\epsilon = 10^{-6}$ devido à não-associatividade da soma em ponto flutuante nas reduções paralelas.