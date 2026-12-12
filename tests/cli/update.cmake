# kirx update（driver/update.hpp・install.sh）。ネットワークを使わないように、最新のリリースは
# 手元に作った git のリポジトリ（環境変数 KIRX_REPO）から調べる。
#
#   cmake -DKIRX=<kirx> -DWORK=<作業ディレクトリ> -DGIT=<git> -P update.cmake
#
# ビルドしたディレクトリの kirx なので、ソースツリーの install.sh を使い、--check だけ使える。
# インストールした kirx の update --check は install.cmake で確かめる。

cmake_minimum_required(VERSION 3.25)

if(NOT KIRX OR NOT WORK OR NOT GIT)
    message(FATAL_ERROR "KIRX と WORK と GIT を指定する")
endif()

file(REMOVE_RECURSE "${WORK}")
file(MAKE_DIRECTORY "${WORK}")

# tags のリリースのタグを付けたリポジトリを dir に作る
function(make_repo dir)
    file(MAKE_DIRECTORY "${dir}")
    set(git "${GIT}" -C "${dir}" -c user.name=kirx -c user.email=kirx@example.invalid)
    execute_process(COMMAND ${git} init -q COMMAND_ERROR_IS_FATAL ANY)
    execute_process(COMMAND ${git} commit -q --allow-empty -m init COMMAND_ERROR_IS_FATAL ANY)
    foreach(tag ${ARGN})
        execute_process(COMMAND ${git} tag ${tag} COMMAND_ERROR_IS_FATAL ANY)
    endforeach()
endfunction()

# kirx update <args> を repo を最新のリリースの取得元にして走らせる
function(run_update repo out_var code_var)
    execute_process(
        COMMAND ${CMAKE_COMMAND} -E env "KIRX_REPO=${repo}" "${KIRX}" update ${ARGN}
        WORKING_DIRECTORY "${WORK}"
        RESULT_VARIABLE code
        OUTPUT_VARIABLE out
        ERROR_VARIABLE err
    )
    set(${out_var} "${out}${err}" PARENT_SCOPE)
    set(${code_var} "${code}" PARENT_SCOPE)
endfunction()

# 新しい版がある（v1.10.0 は v1.9.0 より新しい。プレリリースのタグは数えない）
make_repo("${WORK}/newer" v0.1.0 v1.9.0 v1.10.0 v2.0.0-rc1)
run_update("${WORK}/newer" out code --check)
if(NOT code EQUAL 0 OR NOT out MATCHES "new kirx version is available: [0-9.]+ → 1\\.10\\.0")
    message(FATAL_ERROR "新しい版を知らせない（${code}）:\n${out}")
endif()

# 最新
make_repo("${WORK}/same" v0.0.1)
run_update("${WORK}/same" out code --check)
if(NOT code EQUAL 0 OR NOT out MATCHES "is up to date")
    message(FATAL_ERROR "最新だと知らせない（${code}）:\n${out}")
endif()

# インストールしていない kirx は更新できない（E0022）
run_update("${WORK}/newer" out code)
if(code EQUAL 0 OR NOT out MATCHES "E0022")
    message(FATAL_ERROR "インストールしていない kirx を更新しようとした（${code}）:\n${out}")
endif()
